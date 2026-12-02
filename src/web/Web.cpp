// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2023 Robert Strouse <https://github.com/rstrouse>
// SPDX-FileCopyrightText: 2026 xkain <https://github.com/xkain>
// Additional terms under AGPL-3.0 section 7(b): see LICENSE.ADDITIONAL-TERMS
#include <WiFi.h>
#include <LittleFS.h>
#include <esp_task_wdt.h>
#include <esp_random.h>
#include <Preferences.h>
#include "mbedtls/md.h"
#include "ConfigSettings.h"
#include "ConfigFile.h"
#include "Utils.h"
// ENABLE_DEV_CORS neutralise l'anti-CSRF et ouvre l'API à toute page du réseau local : réservé à
// esp32_dev, le seul environnement à poser FW_TRACE. Un binaire box_eth a déjà été publié avec.
#if defined(ENABLE_DEV_CORS) && !FW_TRACE
#error "ENABLE_DEV_CORS est reserve a l'environnement esp32_dev (cf. platformio.ini)"
#endif
#include "somfy/Somfy.h"
#include "WResp.h"
#include "Web.h"
#include "FwInfo.h"
#include "WebCommon.h"
#include "WebStatic.h"
#include "WebAuth.h"
#include "WebI18n.h"
#include "WebRemotes.h"
#include "WebNetwork.h"
#include "WebSystem.h"
#include "WebShadesRest.h"
#include "WebRadioCommands.h"

extern ConfigSettings settings;
extern Web webServer;

char g_content[WEB_MAX_RESPONSE];

// General responses
const char _response_404[] = "404: Service Not Found";

// Encodings
const char _encoding_text[] = "text/plain";
const char _encoding_html[] = "text/html";
const char _encoding_json[] = "application/json";

// CSP du document racine (index.html) uniquement -- pas des assets, qui n'exécutent rien par
// eux-mêmes. 'unsafe-inline' est nécessaire des deux côtés : index.html porte un <script> inline
// (détection du thème avant le premier paint, cf. data-dev/index.html) ainsi que des attributs
// onclick=, et de nombreux style="" inline (cf. data-dev/index.html/index.js). connect-src liste
// tout ce que l'UI contacte en XHR/fetch/WebSocket : l'API REST et le WebSocket temps réel sur le
// device lui-même (port 8080, cf. Sockets.cpp), le serveur HTTP synchrone dédié aux opérations
// OTA bloquantes (port 8082, cf. WebGitSync.cpp -- GIT_SYNC_SERVER_PORT), plus GitHub pour la
// vérification de mises à jour (raw.githubusercontent.com pour le changelog, api.github.com pour
// les releases). Toute nouvelle origine contactée depuis index.js doit être ajoutée ici, sous
// peine de blocage silencieux par le navigateur.
static const char _csp[] PROGMEM =
  "default-src 'self'; script-src 'self' 'unsafe-inline'; "
  "style-src 'self' 'unsafe-inline'; img-src 'self' data:; "
  // xkain.github.io : catalogue des mises à jour, images et notes de version (OTA_CATALOG_URL,
  // 00-bootstrap.js). Sans lui, la page Firmware ne peut rien lire : le navigateur bloque la
  // requête avant de l'envoyer (« NetworkError »).
  "connect-src 'self' https://xkain.github.io https://raw.githubusercontent.com "
  "ws://*:8080 wss://*:8080; "
  "object-src 'none'; base-uri 'self'; frame-ancestors 'none'";

AsyncWebServer apiServer(8081);
AsyncWebServer server(80);
void Web::startup() {
  Serial.println("Launching web server...");
  this->loadApiSecret();
}
// Charge utile HMAC composee dans un tampon de PILE, et non par concatenation de String : chaque
// `String(...) + ":" + ...` fabriquerait 4 a 6 objets String intermediaires (String n'a pas
// d'optimisation "petite chaine" sur ce coeur), et ces fonctions sont sur le chemin de CHAQUE
// requete authentifiee (Web::checkAuth). Dimensionnements : le PIN fait au plus 4 caracteres et
// l'identifiant comme le mot de passe au plus 32 (char[5]/char[33] dans SecuritySettings), plus une
// adresse IPv4 de 15 caracteres et 2 separateurs.
bool Web::createAPIPinToken(const IPAddress ipAddress, const char *pin, char *token) {
  char payload[48];
  snprintf(payload, sizeof(payload), "%s:%u.%u.%u.%u", pin, ipAddress[0], ipAddress[1], ipAddress[2], ipAddress[3]);
  return this->createAPIToken(payload, token);
}
bool Web::createAPIPasswordToken(const IPAddress ipAddress, const char *username, const char *password, char *token) {
  char payload[96];
  snprintf(payload, sizeof(payload), "%s:%s:%u.%u.%u.%u", username, password, ipAddress[0], ipAddress[1], ipAddress[2], ipAddress[3]);
  return this->createAPIToken(payload, token);
}
void Web::loadApiSecret() {
  Preferences p;
  p.begin("authkey", false);
  String existing = p.getString("secret", "");
  if(existing.length() == sizeof(this->apiSecret) - 1) {
    strlcpy(this->apiSecret, existing.c_str(), sizeof(this->apiSecret));
  }
  else {
    uint8_t buf[32];
    esp_fill_random(buf, sizeof(buf));
    // Curseur explicite plutôt que `strcat` : ce dernier reparcourt la chaîne depuis le début à
    // chaque octet, soit 32 parcours pour 64 caractères. Sans conséquence ici (une fois par vie de
    // l'appareil), mais c'est le même motif que createAPIToken() ci-dessous, lui sur le chemin de
    // CHAQUE requête authentifiée : autant que les deux se lisent pareil.
    char *w = this->apiSecret;   // `p` est déjà pris par l'objet Preferences de cette fonction
    for(uint8_t i = 0; i < sizeof(buf); i++) w += sprintf(w, "%02x", (int)buf[i]);
    p.putString("secret", this->apiSecret);
    Serial.println(F("Generated new API signing secret."));
  }
  p.end();
}
// mbedtls_md_setup() fait DEUX allocations sur le tas (cf. mbedtls/md.c) : le contexte SHA-256
// (~116 octets) et, en mode HMAC, un tampon calloc(2, block_size) = 128 octets -- aucune des deux
// n'est rendue sans mbedtls_md_free(), que l'en-tête de la bibliothèque rend explicitement
// obligatoire. Sans elle, chaque appel abandonnerait ~264 octets en PERMANENCE, éparpillés dans
// l'unique région qui porte le libre utile : le plus gros bloc CONTIGU s'effondrerait bien plus
// vite que le total libre, exactement la ressource dont dépend une poignée de main TLS
// (GIT_TLS_MIN_HEAP_BYTES, GitOTA.cpp). Cette fonction est appelée pour CHAQUE requête HTTP
// authentifiée (checkAuth), CHAQUE poignée de main WebSocket et chaque requête du serveur OTA
// synchrone -- dès qu'un PIN ou un mot de passe est actif, un simple chargement de page en
// déclenche déjà une vingtaine.
//
// mbedtls_md_init() en tête pour la même raison de contrat : md_free() ne doit être appelée que sur
// un contexte initialisé, et setup() laisse le contexte intact quand elle échoue -- sans init(), la
// libération porterait sur des pointeurs de pile non initialisés.
bool Web::createAPIToken(const char *payload, char *token) {
    byte hmacResult[32];
    mbedtls_md_context_t ctx;
    mbedtls_md_init(&ctx);
    token[0] = '\0';
    if(mbedtls_md_setup(&ctx, mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), 1) != 0) {
        // Tas épuisé : on rend le contexte et on laisse `token` VIDE, en signalant l'échec.
        // Les appelants doivent traiter ce cas comme "non authentifié" -- cf. Web::checkAuth(),
        // qui refuse explicitement un jeton vide : sans ce garde-fou, un client envoyant un
        // en-tête `apikey:` vide (ce que fait deviceFetch() tant qu'aucune session n'est ouverte,
        // cf. 10-core-utils.js) aurait été comparé à une chaîne vide... et accepté.
        mbedtls_md_free(&ctx);
        return false;
    }
    mbedtls_md_hmac_starts(&ctx, (const unsigned char *)this->apiSecret, strlen(this->apiSecret));
    mbedtls_md_hmac_update(&ctx, (const unsigned char *)payload, strlen(payload));
    mbedtls_md_hmac_finish(&ctx, hmacResult);
    mbedtls_md_free(&ctx);
    // Curseur explicite (cf. loadApiSecret) : cette fonction s'exécute pour chaque requête
    // authentifiée, chaque poignée de main WebSocket et chaque requête du port 8082 -- `strcat`
    // y paierait ses 32 parcours complets à chaque fois.
    char *p = token;
    for(size_t i = 0; i < sizeof(hmacResult); i++) p += sprintf(p, "%02x", (int)hmacResult[i]);
    return true;
}
bool Web::createAPIToken(const IPAddress ipAddress, char *token) {
    // Résultat RÉELLEMENT propagé (il était jusqu'ici écrasé par un `return true` inconditionnel,
    // et `String payload` était déclarée puis jamais utilisée) : c'est ce booléen qui permet à
    // checkAuth() de distinguer "jeton calculé, il ne correspond pas" de "jeton pas calculable".
    if(settings.Security.type == security_types::Password) return createAPIPasswordToken(ipAddress, settings.Security.username, settings.Security.password, token);
    else if(settings.Security.type == security_types::PinEntry) return createAPIPinToken(ipAddress, settings.Security.pin, token);
    char payload[24];
    snprintf(payload, sizeof(payload), "%u.%u.%u.%u", ipAddress[0], ipAddress[1], ipAddress[2], ipAddress[3]);
    return createAPIToken(payload, token);
}
// Cf. WebCommon.h pour le contexte complet (bug trouvé en test matériel réel, étape 5e).
void asyncBodyHandler(AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total) {
  if(total == 0) return;
  // Borne sur `total` : c'est le Content-Length ANNONCÉ PAR LE CLIENT, donc une valeur non fiable.
  // Sans plafond, une requête déclarant 40 Ko ferait réserver ici 40 Ko D'UN SEUL BLOC CONTIGU,
  // conservés pendant toute la vie de la requête -- exactement la ressource que réclame une poignée
  // de main mbedTLS (GIT_TLS_MIN_HEAP_BYTES, cf. GitOTA.cpp), et le tout sur des routes dont /login,
  // non authentifiée par construction. Le plafond est très large devant le plus gros corps
  // réellement émis par l'UI (quelques centaines d'octets) tout en restant sans commune mesure avec
  // le budget TLS.
  // Au-delà, on n'alloue rien : asyncHasBody() renvoie donc false et le handler retombe sur son
  // propre chemin d'erreur "corps absent", au lieu d'un refus HTTP explicite -- les callbacks onBody
  // s'exécutent AVANT le handler principal, une réponse envoyée d'ici serait de toute façon écrasée
  // par celle du handler.
  if(total > ASYNC_MAX_BODY_BYTES) {
    if(index == 0)
      Serial.printf("Body of %s rejected: %u bytes > limit %u\n",
        request->url().c_str(), (unsigned)total, (unsigned)ASYNC_MAX_BODY_BYTES);
    return;
  }
  if(request->_tempObject == nullptr) {
    request->_tempObject = malloc(total + 1);
    if(request->_tempObject == nullptr) return;
    ((char*)request->_tempObject)[total] = '\0';
  }
  // Garde défensive : le parseur borne normalement la somme des chunks au Content-Length annoncé,
  // mais ce buffer est dimensionné sur une valeur d'origine cliente -- on ne lui fait pas confiance
  // au point d'écrire hors bornes si un corps mal formé venait à la dépasser.
  if(index + len > total) return;
  memcpy((uint8_t*)request->_tempObject + index, data, len);
}
// Cf. le commentaire détaillé sur ces trois fonctions dans WebCommon.h.
static volatile bool g_fsUploadHoldsLock = false;
static File g_fsUploadFile;
bool fsUploadLockAcquire(const char *path) {
  if(fsLocked) return false;
  g_fsUploadFile = LittleFS.open(path, "w");
  if(!g_fsUploadFile) return false;
  fsLocked = true;
  g_fsUploadHoldsLock = true;
  return true;
}
bool fsUploadWrite(const uint8_t *data, size_t len) {
  if(!g_fsUploadHoldsLock || !g_fsUploadFile) return false;
  return g_fsUploadFile.write(data, len) == len;
}
void fsUploadLockRelease() {
  if(!g_fsUploadHoldsLock) return;
  g_fsUploadHoldsLock = false;
  // Fermeture ICI, et nulle part ailleurs : le drapeau de propriété est le seul point qui sache si
  // ce handle est encore le nôtre. Un rappel de déconnexion tardif (cf. WebCommon.h) trouve le
  // drapeau à false et ressort sans toucher au fichier d'un autre téléversement.
  if(g_fsUploadFile) g_fsUploadFile.close();
  fsLocked = false;
}
bool fsLockTake() {
  bool expected = false;
  return fsLocked.compare_exchange_strong(expected, true);
}
void fsLockGive() { fsLocked = false; }
bool asyncHasBody(AsyncWebServerRequest *request) {
  return request->_tempObject != nullptr;
}
String asyncGetBody(AsyncWebServerRequest *request) {
  return request->_tempObject ? String((char*)request->_tempObject) : String();
}
static char g_noBody[1] = "";
char *asyncBodyPtr(AsyncWebServerRequest *request) {
  return request->_tempObject ? (char *)request->_tempObject : g_noBody;
}
size_t asyncBodyLen(AsyncWebServerRequest *request) {
  return request->_tempObject ? strlen((char *)request->_tempObject) : 0;
}

// Posé par build_data_image.py::_set_build_cache_flag (CPPDEFINES, pas un fichier LittleFS -- décidé
// une fois pour toutes à la compilation) : 1 sur une release propre (?v= sans suffixe "-dev-"),
// 0 sinon. Le défaut à 0 ici couvre les environnements où le pre-script ne tourne pas (ex. build
// natif de tests) : on reste alors sur le comportement sûr, jamais de cache long.
#ifndef BUILD_ASSET_CACHE_IMMUTABLE
#define BUILD_ASSET_CACHE_IMMUTABLE 0
#endif

// Compteur de réponses fichier LittleFS en cours d'émission sur la tâche async_tcp. AsyncFileResponse
// conserve un `File` OUVERT pendant toute la durée du transfert (fermé dans son destructeur) :
// tester fsLocked au début de handleStreamFile() ne protège donc que l'INSTANT de la requête, pas
// la fenêtre de streaming qui suit. Sans ce compteur, une OTA qui pose le verrou puis écrit la
// partition pendant qu'un asset est encore en cours d'envoi ferait cohabiter une écriture LittleFS
// (tâche principale) avec un handle de lecture ouvert (async_tcp) -- exactement la configuration de
// l'assert interne "lfs_mlist_isopen" (cf. le verrouillage symétrique côté écriture dans
// WebI18n.cpp::handleUploadLangBody).
// Le compteur est incrémenté/décrémenté par TrackedFileResponse ci-dessous ; il redescend dès la
// fin réelle du transfert (la réponse est détruite dans AsyncWebServerRequest::_onAck() sitôt
// terminée, PAS à la fermeture de la connexion keep-alive), la fenêtre reste donc courte.
static std::atomic<uint16_t> g_asyncFileReaders{0};

// Seul rôle : rendre observable la durée de vie du `File` détenu par AsyncFileResponse. On n'hérite
// que pour instrumenter le destructeur -- aucun comportement de la réponse n'est modifié.
// fs::FS pleinement qualifié, PAS `FS` : AsyncFileResponse déclare en privé son propre alias
// `using FS = fs::FS`, qui masque le nom global à l'intérieur de toute classe dérivée -- l'écrire
// non qualifié ici ne compile pas ("'using FS = class fs::FS' is private within this context").
class TrackedFileResponse : public AsyncFileResponse {
  public:
    TrackedFileResponse(fs::FS &fs, const String &path, const char *contentType)
      : AsyncFileResponse(fs, path, contentType) { g_asyncFileReaders++; }
    ~TrackedFileResponse() { g_asyncFileReaders--; }
};

bool Web::waitForFileReaders(uint32_t timeoutMs) {
  // À n'appeler qu'APRÈS avoir posé fsLocked : le verrou empêche toute NOUVELLE réponse fichier de
  // démarrer (handleStreamFile() répond 500 tant qu'il est tenu), cette attente ne fait que drainer
  // celles déjà en vol -- sans quoi on attendrait un compteur qu'un flux continu de requêtes pourrait
  // maintenir indéfiniment au-dessus de zéro. Modèle "verrouiller puis drainer", pas de verrou côté
  // lecteur : deux assets servis en parallèle (chargement de page normal) restent parfaitement
  // concurrents, ce qu'un verrou d'exclusion aurait cassé.
  uint32_t start = millis();
  while(g_asyncFileReaders > 0) {
    if((uint32_t)(millis() - start) >= timeoutMs) {
      // Volontairement non bloquant au-delà du budget : mieux vaut poursuivre l'OTA (risque résiduel
      // identique à l'existant) que de figer la tâche principale sur un transfert qui ne se termine
      // pas -- un client disparu sans FIN garderait sinon le compteur à 1 jusqu'au timeout TCP.
      Serial.printf("Timed out waiting for file readers (%u still running)\n",
        (unsigned)g_asyncFileReaders);
      return false;
    }
    wdtReset();
    delay(10);
  }
  return true;
}

void Web::handleStreamFile(AsyncWebServerRequest *request, const char *filename, const char *contentType, bool isRootDocument, bool alwaysGzipped, bool immutableVersioned) {
  if(fsLocked) {
    // 503 + Retry-After, et non 500 : le fichier existe, il est momentanément inaccessible
    // (installation de langue, OTA). C'est cette distinction qui dit au client de RÉESSAYER plutôt
    // que de conclure que l'asset est cassé -- index.html s'en sert pour ne pas basculer sur son
    // repli de dev, qui chargerait douze fichiers absents du firmware (cf. __onAssetError).
    AsyncWebServerResponse *busy = request->beginResponse(503, _encoding_json, "{\"status\":\"ERROR\",\"desc\":\"Filesystem update in progress\"}");
    busy->addHeader("Retry-After", "5");
    request->send(busy);
    return;
  }
  AsyncWebServerResponse *response;
  if(alwaysGzipped) {
    // Cf. commentaire de handleStreamFile dans Web.h : ces fichiers n'existent JAMAIS en clair sur
    // le device, on interroge donc directement leur variante .gz -- un seul lookup, toujours
    // gagnant, au lieu des deux lookups ratés du chemin générique ci-dessous.
    String gzFilename = String(filename) + ".gz";
    if(!LittleFS.exists(gzFilename)) {
      request->send(404, _encoding_text, "404: Not Found");
      return;
    }
    wdtReset();
    // new TrackedFileResponse(...) plutôt que request->beginResponse(LittleFS, ...) : cette dernière
    // se contente de construire un AsyncFileResponse (cf. WebResponses.cpp), on substitue la
    // sous-classe instrumentée -- cf. g_asyncFileReaders ci-dessus. La réponse est détruite par la
    // bibliothèque comme n'importe quelle autre.
    response = new TrackedFileResponse(LittleFS, gzFilename, contentType);
    response->addHeader("Content-Encoding", "gzip");
  }
  else {
    // shades.cfg vit sur la partition cfg (cf. CfgStore) : la route de diagnostic /shades.cfg
    // doit le chercher là, tout le reste sur le filesystem principal.
    fs::FS &fs = CfgStore::fsFor(filename);
    if(!fs.exists(filename) && !fs.exists(String(filename) + ".gz")) {
      request->send(404, _encoding_text, "404: Not Found");
      return;
    }
    wdtReset();
    // Même substitution que dans la branche alwaysGzipped ci-dessus. Le repli automatique sur
    // filename+".gz" (cf. commentaire de handleStreamFile dans Web.h) est assuré par le constructeur
    // d'AsyncFileResponse lui-même, que TrackedFileResponse ne fait que relayer : comportement
    // inchangé.
    response = new TrackedFileResponse(fs, filename, contentType);
  }
  this->applyAssetHeaders(response, isRootDocument, immutableVersioned);
  request->send(response);
  wdtReset();
}
void Web::handleEmbeddedAsset(AsyncWebServerRequest *request, const uint8_t *data, size_t len, const char *contentType, bool isRootDocument, bool immutableVersioned) {
  AsyncWebServerResponse *response = request->beginResponse(200, contentType, data, len);
  response->addHeader("Content-Encoding", "gzip");
  this->applyAssetHeaders(response, isRootDocument, immutableVersioned);
  request->send(response);
}
void Web::applyAssetHeaders(AsyncWebServerResponse *response, bool isRootDocument, bool immutableVersioned) {
  if(isRootDocument) {
    // Jamais de cache aveugle sur le document qui référence les URLs versionnées ?v= des autres
    // assets (cf. commentaire de handleStreamFile dans Web.h) ; no-store empêche même une mise en
    // cache locale, must-revalidate impose au client de revérifier auprès du device avant toute
    // réutilisation, même hors ligne dans certains navigateurs.
    response->addHeader("Cache-Control", "no-store, no-cache, must-revalidate, max-age=0");
    // String(FPSTR(...)) plutôt que FPSTR(...) passé tel quel : addHeader() n'a pas de surcharge
    // pour const __FlashStringHelper*, seulement (const char*, const char*) et (String, String) --
    // la conversion explicite lève toute ambiguïté de résolution de surcharge.
    response->addHeader("Content-Security-Policy", String(FPSTR(_csp)));
    response->addHeader("X-Content-Type-Options", "nosniff");
  }
  else if(immutableVersioned && BUILD_ASSET_CACHE_IMMUTABLE) {
    // Release propre uniquement (cf. BUILD_ASSET_CACHE_IMMUTABLE ci-dessus et le commentaire de
    // handleStreamFile dans Web.h) : le contenu sous cette URL exacte ne peut plus changer, le
    // navigateur peut donc la garder un an sans jamais revalider.
    response->addHeader("Cache-Control", "max-age=31536000, immutable");
  }
  else {
    // Tout le reste (assets non versionnés, ou versionnés mais en build de dev) : jamais de cache
    // long -- cf. commentaire de handleStreamFile dans Web.h, ce cache combiné au ?v= a déjà
    // produit un JS/CSS périmé après reflash/AP/erase à deux reprises en développement actif.
    response->addHeader("Cache-Control", "no-cache, must-revalidate");
  }
}
void Web::handleNotFound(AsyncWebServerRequest *request) {
  if(request->method() == AsyncHttp::OPTIONS) {
    request->send(200, _encoding_text, "OK");
    return;
  }
  DBG_PRINT(F("404: "));
  DBG_PRINTLN(request->url());
  request->send(404, _encoding_text, "404: Not Found");
}
void Web::sendError(AsyncWebServerRequest *request, int httpCode, const char *desc, const char *errCode) {
  char buf[192];
  if(errCode) snprintf(buf, sizeof(buf), "{\"status\":\"ERROR\",\"code\":\"%s\",\"desc\":\"%s\"}", errCode, desc);
  else snprintf(buf, sizeof(buf), "{\"status\":\"ERROR\",\"desc\":\"%s\"}", desc);
  request->send(httpCode, _encoding_json, buf);
}
void Web::rejectMethod(AsyncWebServerRequest *request) { this->sendError(request, 405, "Invalid Http method"); }
// operator new avorte sur échec (LinkTrim.cpp) : sous une rafale de connexions, un état de
// sérialisation de ~2,2 Ko suffisait à redémarrer l'appareil. Refuser avant d'allouer.
#define WEB_MIN_HEAP_BYTES 8192
bool Web::refuseIfLowMemory(AsyncWebServerRequest *request) {
  if(ESP.getMaxAllocHeap() >= WEB_MIN_HEAP_BYTES) return false;
  AsyncWebServerResponse *busy = request->beginResponse(503, _encoding_json, "{\"status\":\"ERROR\",\"desc\":\"Device low on memory, please retry.\"}");
  busy->addHeader("Retry-After", "2");
  request->send(busy);
  return true;
}
void Web::handleDeserializationError(AsyncWebServerRequest *request, DeserializationError &err) {
    switch (err.code()) {
    case DeserializationError::InvalidInput:
      webServer.sendError(request, 400, "Invalid JSON payload");
      break;
    case DeserializationError::NoMemory:
      webServer.sendError(request, 500, "Out of memory parsing JSON");
      break;
    default:
      webServer.sendError(request, 400, "General JSON Deserialization failed");
      break;
    }
}
static String hostOf(String authority) {
  int scheme = authority.indexOf("://");
  if(scheme >= 0) authority = authority.substring(scheme + 3);
  int end = authority.indexOf('/');
  if(end >= 0) authority = authority.substring(0, end);
  end = authority.indexOf(':');
  if(end >= 0) authority = authority.substring(0, end);
  authority.toLowerCase();
  return authority;
}
// Sans CORS, une page tierce ne lit pas les réponses mais peut toujours ENVOYER une requête
// simple (formulaire, image) : c'est ce qui est refusé ici, sécurité désactivée comprise.
bool Web::fromForeignSite(AsyncWebServerRequest *request) {
#ifdef ENABLE_DEV_CORS
  return false;
#else
  if(request->hasHeader("Sec-Fetch-Site")) return request->header("Sec-Fetch-Site").equalsIgnoreCase("cross-site");
  if(!request->hasHeader("Origin")) return false;
  return hostOf(request->header("Origin")) != hostOf(request->header("Host"));
#endif
}
bool Web::checkAuth(AsyncWebServerRequest *request, bool cfg) {
  if(this->fromForeignSite(request)) return false;
  if(settings.Security.type == security_types::None) return true;
  if(!cfg && (settings.Security.permissions & static_cast<uint8_t>(security_permissions::ConfigOnly)) == 0x01) return true;
  if(!request->hasHeader("apikey")) return false;
  char token[65];
  memset(token, 0x00, sizeof(token));
  // Résultat de createAPIToken() vérifié, et jeton vide refusé : le calcul peut échouer proprement
  // quand le tas ne permet plus d'allouer le contexte HMAC (cf. createAPIToken() ci-dessus), et
  // laisse alors `token` vide. Sans ces deux gardes, la comparaison qui suit opposerait une chaîne
  // vide à l'en-tête reçu -- or l'interface envoie littéralement `apikey:` (vide) tant qu'aucune
  // session n'est ouverte (deviceFetch/getJSON, cf. 10-core-utils.js). Une pénurie de mémoire
  // ouvrirait donc l'API à tout client non authentifié, exactement au moment où l'appareil est le
  // plus fragile.
  if(!this->createAPIToken(request->client()->remoteIP(), token)) return false;
  if(token[0] == '\0') return false;
  return secureEquals(token, request->header("apikey").c_str());
}
bool Web::isAuthenticated(AsyncWebServerRequest *request, bool cfg) {
  if(this->checkAuth(request, cfg)) return true;
  if(this->fromForeignSite(request)) {
    request->send(403, _encoding_text, "Forbidden");
    return false;
  }
  // Une clé présente mais invalide DOIT répondre comme une clé absente : sans ce send(), la
  // requête restait sans réponse et le client attendait son timeout au lieu de voir un refus
  // explicite (et donc de redemander une authentification).
  DBG_PRINTF("Not authenticated: %s\n", request->url().c_str());
  request->send(401, _encoding_text, "Unauthorized API Key");
  return false;
}

void Web::begin() {
  Serial.println("Creating Web MicroServices...");
  // CORS n'est nécessaire que pour développer data-dev/ depuis une origine distincte du device
  // (ex: http://localhost:8000). En usage normal tout est same-origin, et CORS ne ferait qu'exposer
  // l'API à d'autres sites. DefaultHeaders est un registre GLOBAL côté ESPAsyncWebServer, partagé
  // par toutes les instances AsyncWebServer : un seul appel couvre server ET apiServer.
#ifdef ENABLE_DEV_CORS
  DefaultHeaders::Instance().addHeader("Access-Control-Allow-Origin", "*");
  DefaultHeaders::Instance().addHeader("Access-Control-Allow-Methods", "*");
  DefaultHeaders::Instance().addHeader("Access-Control-Allow-Headers", "*");
#endif
  // Pas d'équivalent à collectHeaders() nécessaire ICI : AsyncWebServerRequest expose tous les
  // en-têtes via hasHeader()/header() sans opt-in. Ne vaut PAS pour le serveur synchrone du port
  // 8082, qui doit les déclarer (cf. WebGitSync::begin).
  apiServer.on("/discovery", AsyncHttp::ANY, WebSystem::handleDiscovery);
  apiServer.on("/rooms", AsyncHttp::ANY, WebShadesRest::handleGetRooms);
  apiServer.on("/shades", AsyncHttp::ANY, WebShadesRest::handleGetShades);
  apiServer.on("/groups", AsyncHttp::ANY, WebShadesRest::handleGetGroups);
  apiServer.on("/schedules", AsyncHttp::ANY, WebShadesRest::handleGetSchedules);
  apiServer.on("/login", AsyncHttp::ANY, WebAuth::handleLogin, nullptr, asyncBodyHandler);
  apiServer.onNotFound([](AsyncWebServerRequest *request) { webServer.handleNotFound(request); });
  apiServer.on("/controller", AsyncHttp::ANY, WebSystem::handleController);
  apiServer.on("/shadeCommand", AsyncHttp::ANY, WebRadioCommands::handleShadeCommand, nullptr, asyncBodyHandler);
  apiServer.on("/groupCommand", AsyncHttp::ANY, WebRadioCommands::handleGroupCommand, nullptr, asyncBodyHandler);
  apiServer.on("/homeCommand", AsyncHttp::ANY, WebRadioCommands::handleHomeCommand, nullptr, asyncBodyHandler);
  apiServer.on("/tiltCommand", AsyncHttp::ANY, WebRadioCommands::handleTiltCommand, nullptr, asyncBodyHandler);
  apiServer.on("/repeatCommand", AsyncHttp::ANY, WebRadioCommands::handleRepeatCommand, nullptr, asyncBodyHandler);
  apiServer.on("/room", AsyncHttp::GET, WebShadesRest::handleRoom);
  apiServer.on("/shade", AsyncHttp::GET, WebShadesRest::handleShade);
  apiServer.on("/group", AsyncHttp::GET, WebShadesRest::handleGroup);
  apiServer.on("/schedule", AsyncHttp::GET, WebShadesRest::handleSchedule);
  // handleSchedule() est un lecteur GET seul par construction (cf. son propre "else: Invalid Http
  // method") -- l'écriture est une fonction ET une route à part, handleSaveSchedule() sur
  // "/saveSchedule" (WebShadesRest.cpp, comme ses jumelles /saveRoom, /saveShade, /saveGroup),
  // jusqu'ici enregistrée UNIQUEMENT sur le port 80 (server), jamais ici. Un client REST tiers --
  // l'intégration Home Assistant, notamment -- qui ne parle qu'au port 8081 ne pouvait donc jamais
  // activer/désactiver un planning : la route qu'il faut atteindre n'existait simplement pas de ce
  // côté, peu importe la méthode HTTP essayée.
  apiServer.on("/saveSchedule", AsyncHttp::ANY, WebShadesRest::handleSaveSchedule, nullptr, asyncBodyHandler);
  apiServer.on("/setPositions", AsyncHttp::ANY, WebRadioCommands::handleSetPositions, nullptr, asyncBodyHandler);
  apiServer.on("/setSensor", AsyncHttp::ANY, WebRadioCommands::handleSetSensor, nullptr, asyncBodyHandler);
  apiServer.on("/backup", AsyncHttp::ANY, [](AsyncWebServerRequest *request) { WebSystem::handleBackup(request); });
  apiServer.on("/reboot", AsyncHttp::ANY, WebSystem::handleReboot);

  WebI18n::registerRoutes(server);
  WebRemotes::registerRoutes(server);

  WebStatic::registerRoutes(server);
  WebAuth::registerRoutes(server);
  WebSystem::registerRoutes(server);
  server.onNotFound([](AsyncWebServerRequest *request) { webServer.handleNotFound(request); });
  WebShadesRest::registerRoutes(server);
  WebRadioCommands::registerRoutes(server);
  WebNetwork::registerRoutes(server);
}
void Web::openListeners() {
  server.begin();
  apiServer.begin();
}
