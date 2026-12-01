// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2023 Robert Strouse <https://github.com/rstrouse>
// SPDX-FileCopyrightText: 2026 xkain <https://github.com/xkain>
// Additional terms under AGPL-3.0 section 7(b): see LICENSE.ADDITIONAL-TERMS
#include <Arduino.h>
#include <ArduinoJson.h>
#include <esp_task_wdt.h>
#include "Utils.h"   // wdtReset()
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include "Sockets.h"
#include "ConfigSettings.h"
#include "somfy/Somfy.h"
#include "NetManager.h"
#include "FwInfo.h"
// createAPIToken() : l'authentification de la poignée de main WebSocket réutilise exactement le même
// calcul de jeton que les routes HTTP, plutôt que d'en introduire un second.
#include "web/Web.h"

extern ConfigSettings settings;
extern NetManager net;
extern SomfyShadeController somfy;
extern SocketEmitter sockEmit;
extern Web webServer;


static AsyncWebServer wsHttp(8080);
static AsyncWebSocket sockWs("/");
// Emplacement 0..SOCK_MAX_CLIENTS-1 -> identifiant AsyncWebSocket (0 = libre) : le reste du firmware
// adresse les clients par emplacement.
static volatile uint32_t g_slotId[SOCK_MAX_CLIENTS];
static uint8_t g_initStep[SOCK_MAX_CLIENTS];

static char g_response[SOCK_MAX_RESPONSE];

// --- Émission différée hors tâche principale ---
//
// async_tcp émet elle aussi (un /shadeCommand appelle moveToTarget(), qui émet ; idem
// addShade/addRoom) pendant que la tâche principale compose dans g_response sous g_sockMutex : y
// attendre le verrou laisserait chaque évènement lwIP survenu entre-temps s'empiler en malloc()
// individuel dans _async_queue.
//
// SOLUTION. Seule la tâche principale parle désormais à sockWs. Toute émission provenant d'une
// autre tâche (async_tcp, tâche d'évènements Arduino/WiFi via NetManager::setConnected()) est composée
// dans un emplacement dédié -- son PROPRE tampon, donc aucun partage avec g_response -- puis publiée
// et envoyée par drainDeferred() au tour de boucle suivant. Les tâches non principales ne prennent
// jamais g_sockMutex et n'exécutent jamais d'I/O réseau : leur temps d'exécution dans beginEmit()/
// endEmit() est borné à quelques microsecondes, quel que soit l'état des clients.
//
// L'API ne change pas : beginEmit() rend toujours un JsonSockEvent*, et chaque site garde son
// endEmit()/endEmitRoom().
//
static sock_defer_slot_t g_deferSlots[SOCK_DEFER_SLOTS];

// Repli quand tous les emplacements sont occupés : l'appelant reçoit un objet qui accepte les
// écritures et n'en conserve aucune (cf. JsonSockEvent::beginDiscard). Partagé entre tâches sans
// verrou, ce qui est sûr parce qu'en mode puits _safecat() court-circuite AVANT toute écriture :
// l'objet n'est jamais lu ni émis.
static JsonSockEvent g_discardSink;
static uint32_t g_droppedEmits = 0;

// Tâche autorisée à dialoguer avec sockWs, capturée dans begin() (appelée depuis setup() via
// NetManager::setup(), donc la tâche principale). Tout le reste passe par la file différée.
static TaskHandle_t g_emitTask = nullptr;
static inline bool onEmitTask() { return xTaskGetCurrentTaskHandle() == g_emitTask; }

// Protège les sections critiques COURTES de ce fichier (allocation d'un emplacement différé,
// masques d'autorisation des clients) : quelques instructions, jamais d'I/O -- à ne pas
// confondre avec g_sockMutex, qui couvre sockWs et g_response sur la tâche principale.
// Déclaré ici, avant ses deux groupes d'utilisateurs.
static portMUX_TYPE g_deferMux = portMUX_INITIALIZER_UNLOCKED;

// --- Authentification des clients WebSocket ---
//
// Sans elle, le serveur n'authentifierait RIEN : à la connexion il enchaînerait directement
// initClients() -> somfy.emitState(num), c'est-à-dire l'état complet de chaque
// équipement, `remoteAddress` compris. Un client pourrait de plus émettre "join:0" pour rejoindre
// ROOM_EMIT_FRAME et recevoir alors TOUTES les trames RF captées, décodées, avec adresse et code
// tournant. Le modèle d'authentification HTTP serait donc intégralement contournable par ce canal,
// y compris avec la sécurité "complète" activée.
//
// MÊME DÉCISION QUE /controller ET /shades (checkAuth avec cfg=false), pas plus stricte : ces deux
// routes exposent déjà exactement les mêmes champs. L'objectif est de fermer le contournement, pas
// de durcir la surface au-delà du reste de l'API -- en mode "config seule" comme en sécurité
// désactivée, la socket reste donc ouverte, exactement comme /shades.
//
// LE JETON ARRIVE PAR L'URL de la poignée de main ("/?apikey=<jeton>") : l'API WebSocket du
// navigateur n'accepte aucun en-tête custom. Le jeton étant déjà transmis en clair dans un en-tête
// HTTP à chaque requête de l'UI, l'exposer dans l'URL de ce même transport ne change pas le modèle
// de menace. Un client refusé reçoit un 401 et n'occupe jamais d'emplacement.
//
// COMPATIBILITÉ CLIENTS TIERS. Ce contrôle ne mord QUE si la sécurité complète est active : à
// Security.type == None (défaut d'usine) comme en mode "config seule", la poignée de main passe
// sans clé, exactement comme avant. Un client non-navigateur qui s'authentifie déjà en HTTP doit,
// lui, ajouter "?apikey=<jeton>" à l'URL de sa socket lorsque la sécurité est activée.
//
// volatile + section critique sur les lectures-modifications-écritures : ces deux masques sont
// écrits par async_tcp (connexion, sockRevokeAllClients() depuis un handler HTTP) ET par la tâche
// principale (déconnexion, loop). On réutilise g_deferMux plutôt que d'introduire un second
// verrou : les sections sont de la même nature (quelques instructions, jamais d'I/O).
static volatile uint16_t g_authedClients = 0;      // bit par emplacement : poignée de main validée
static volatile uint16_t g_pendingDisconnect = 0;  // bit par emplacement : session révoquée, à couper

bool sockClientAuthorized(uint8_t num) {
  if(num >= SOCK_MAX_CLIENTS) return false;
  return (g_authedClients & (1u << num)) != 0;
}

void sockRevokeAllClients() {
  portENTER_CRITICAL(&g_deferMux);
  g_pendingDisconnect |= g_authedClients;
  g_authedClients = 0;
  portEXIT_CRITICAL(&g_deferMux);
}

static AsyncWebSocketClient *sockClient(uint8_t num) {
  if(num >= SOCK_MAX_CLIENTS) return nullptr;
  uint32_t id = g_slotId[num];
  return id ? sockWs.client(id) : nullptr;
}

static int8_t sockSlotOf(uint32_t id) {
  for(uint8_t i = 0; i < SOCK_MAX_CLIENTS; i++)
    if(g_slotId[i] == id) return i;
  return -1;
}

// Même calcul déterministe que Web::checkAuth() (HMAC secret+IP+identifiants), donc aucune session
// à mémoriser. Exécutée sur async_tcp, avant la mise à niveau en WebSocket.
static bool sockHandshakeAuthorized(AsyncWebServerRequest *request) {
  if(sockEmit.connectedClients() >= SOCK_MAX_CLIENTS) return false;
  // Sécurité désactivée, ou mode "config seule" (la socket ne transporte que de l'état/du contrôle,
  // pas de la configuration) : rien à vérifier -- cf. Web::checkAuth(request, false).
  if(settings.Security.type == security_types::None) return true;
  if((settings.Security.permissions & static_cast<uint8_t>(security_permissions::ConfigOnly)) == 0x01) return true;
  const AsyncWebParameter *key = request->getParam("apikey");
  if(!key) return false;
  char expected[65];
  memset(expected, 0x00, sizeof(expected));
  // Échec de calcul et jeton vide refusés explicitement, pour la même raison que Web::checkAuth() :
  // "?apikey=" vide serait jugé égal à un `expected` resté vide après un échec d'allocation.
  if(!webServer.createAPIToken(request->client()->remoteIP(), expected)) return false;
  if(expected[0] == '\0') return false;
  return secureEquals(key->value().c_str(), expected);
}

void sockSendFrame(uint8_t num, const char *payload) {
  size_t len = payload ? strlen(payload) : 0;
  if(len == 0) return;
  // Un seul tampon partagé par tous les destinataires ; il vit tant qu'une file d'envoi le retient.
  AsyncWebSocketSharedBuffer buf;
  for(uint8_t i = 0; i < SOCK_MAX_CLIENTS; i++) {
    if(num != 255 && i != num) continue;
    if(!sockClientAuthorized(i)) continue;
    AsyncWebSocketClient *c = sockClient(i);
    if(!c) continue;
    if(!buf) buf = std::make_shared<std::vector<uint8_t>>((const uint8_t *)payload, (const uint8_t *)payload + len);
    c->text(buf);
  }
}

static sock_defer_slot_t *acquireDeferSlot() {
  sock_defer_slot_t *slot = nullptr;
  portENTER_CRITICAL(&g_deferMux);
  for(uint8_t i = 0; i < SOCK_DEFER_SLOTS; i++) {
    if(g_deferSlots[i].state == SOCK_SLOT_FREE) {
      g_deferSlots[i].state = SOCK_SLOT_COMPOSING;
      g_deferSlots[i].owner = (void *)xTaskGetCurrentTaskHandle();
      slot = &g_deferSlots[i];
      break;
    }
  }
  portEXIT_CRITICAL(&g_deferMux);
  return slot;
}

// Retrouve l'emplacement que la tâche courante est en train de composer. Sans état par tâche : une
// tâche donnée n'a jamais plus d'une composition différée en cours (beginEmit -> endEmit est une
// séquence linéaire, sans imbrication hors tâche principale).
static sock_defer_slot_t *currentDeferSlot() {
  void *self = (void *)xTaskGetCurrentTaskHandle();
  for(uint8_t i = 0; i < SOCK_DEFER_SLOTS; i++) {
    if(g_deferSlots[i].state == SOCK_SLOT_COMPOSING && g_deferSlots[i].owner == self)
      return &g_deferSlots[i];
  }
  return nullptr;
}

// Protège sockWs / g_response / SocketEmitter::json contre les accès concurrents : les handlers
// Web s'exécutent sur async_tcp pendant que loop() (RF, planification, git.loop()) continue sur la
// tâche principale. Récursif car loop() -> initClients() -> emitState()/emitSockets() rappellent
// beginEmit()/endEmit() depuis la MÊME tâche. Pris dans beginEmit() et rendu dans
// endEmit()/endEmitRoom(), donc tenu à travers l'appelant le temps qu'il compose son JSON : tout
// site d'appel doit faire correspondre chaque beginEmit() à un endEmit()/endEmitRoom(), sur TOUS
// les chemins.
static SemaphoreHandle_t g_sockMutex = xSemaphoreCreateRecursiveMutex();

bool room_t::isJoined(uint8_t num) {
  for(uint8_t i = 0; i < sizeof(this->clients); i++) { 
    if(this->clients[i] == num) return true; 
  } 
  return false; 
}
bool room_t::join(uint8_t num) {
  if(this->isJoined(num)) return true; 
  for(uint8_t i = 0; i < sizeof(this->clients); i++) { 
    if(this->clients[i] == 255) { 
      this->clients[i] = num; 
      return true; 
    } 
  }
  return false;  
}
bool room_t::leave(uint8_t num) { 
  if(!this->isJoined(num)) return false; 
  for(uint8_t i = 0; i < sizeof(this->clients); i++) { 
    if(this->clients[i] == num) this->clients[i] = 255; 
  } 
  return true;
}
void room_t::clear() {
  memset(this->clients, 255, sizeof(this->clients));
}
uint8_t room_t::activeClients() {
  uint8_t n = 0;
  for(uint8_t i = 0; i < sizeof(this->clients); i++) {
    if(this->clients[i] != 255) n++;
  }
  return n;
}
/*********************************************************************
 * SocketEmitter class members
 ********************************************************************/
void SocketEmitter::startup() {
  
}
void SocketEmitter::openListener() { wsHttp.begin(); }
void SocketEmitter::begin() {
  for(uint8_t i = 0; i < SOCK_MAX_ROOMS; i++) this->rooms[i].clear();
  // Capture de la tâche propriétaire de sockWs : begin() est appelée depuis setup(), donc sur la
  // tâche principale. Toute émission venant d'ailleurs sera différée (cf. le commentaire sur
  // l'émission différée en tête de ce fichier).
  g_emitTask = xTaskGetCurrentTaskHandle();
  sockWs.onEvent(this->wsEvent);
  sockWs.handleHandshake(sockHandshakeAuthorized);
  wsHttp.addHandler(&sockWs);
  Serial.println("Socket Server Started...");
}
void SocketEmitter::loop() {
  // Garde indispensable : cette fonction est aussi atteinte depuis NetManager::setConnected(), qui
  // s'exécute sur la tâche d'évènements Arduino/WiFi. La tâche principale draine à chaque tour.
  if(!onEmitTask()) return;
  xSemaphoreTakeRecursive(g_sockMutex, portMAX_DELAY);
  if(g_pendingDisconnect) {
    portENTER_CRITICAL(&g_deferMux);
    uint16_t pending = g_pendingDisconnect;
    g_pendingDisconnect = 0;
    portEXIT_CRITICAL(&g_deferMux);
    for(uint8_t i = 0; i < SOCK_MAX_CLIENTS; i++) {
      if((pending & (1u << i)) == 0) continue;
      AsyncWebSocketClient *c = sockClient(i);
      if(!c) continue;
      Serial.printf("Socket [%u]: session revoked, disconnecting\n", i);
      c->close();
    }
  }
  this->initClients();
  this->drainDeferred();
  // Libère les clients partis ; WS_EVT_DISCONNECT est émis ici, donc sur la tâche principale.
  sockWs.cleanupClients(255);
  xSemaphoreGiveRecursive(g_sockMutex);
}
bool SocketEmitter::isDirectEmit() { return onEmitTask(); }
JsonSockEvent *SocketEmitter::beginEmit(const char *evt) {
  // Hors tâche principale : composition dans un emplacement dédié, sans verrou ni I/O -- cf. le
  // commentaire détaillé sur l'émission différée en tête de ce fichier.
  if(!onEmitTask()) {
    sock_defer_slot_t *slot = acquireDeferSlot();
    if(!slot) {
      // Tous les emplacements occupés : l'évènement est abandonné plutôt que d'attendre (attendre
      // reviendrait à réintroduire exactement le blocage que ce mécanisme supprime). Perte
      // acceptable : les émissions concernées sont des états qu'une émission ultérieure réactualise,
      // ou des échos d'évènement dont la disparition est cosmétique.
      g_droppedEmits++;
      if((g_droppedEmits % 50) == 1)
        Serial.printf("Deferred socket send dropped (no free slot, total %lu)\n",
          (unsigned long)g_droppedEmits);
      g_discardSink.beginDiscard();
      return &g_discardSink;
    }
    slot->json.beginEvent(evt, slot->buf, sizeof(slot->buf));
    return &slot->json;
  }
  // Rendu par endEmit()/endEmitRoom() -- voir le commentaire sur g_sockMutex.
  xSemaphoreTakeRecursive(g_sockMutex, portMAX_DELAY);
  this->json.beginEvent(evt, g_response, sizeof(g_response));
  return &this->json;
}
void SocketEmitter::endEmit(uint8_t num) {
  if(!onEmitTask()) {
    sock_defer_slot_t *slot = currentDeferSlot();
    // Pas d'emplacement : beginEmit() avait renvoyé le puits, il n'y a rien à publier.
    if(!slot) return;
    slot->json.closeEvent();
    slot->num = num;
    slot->room = -1;
    slot->state = SOCK_SLOT_READY;   // publication : à partir d'ici, l'emplacement appartient au drainage
    return;
  }
  this->json.endEvent(num);
  xSemaphoreGiveRecursive(g_sockMutex);
}
void SocketEmitter::endEmitRoom(uint8_t room) {
  if(!onEmitTask()) {
    sock_defer_slot_t *slot = currentDeferSlot();
    if(!slot) return;
    slot->json.closeEvent();
    slot->num = 255;
    slot->room = (room < SOCK_MAX_ROOMS) ? (int8_t)room : -1;
    slot->state = SOCK_SLOT_READY;
    return;
  }
  if(room < SOCK_MAX_ROOMS) {
    room_t *r = &this->rooms[room];
    for(uint8_t i = 0; i < sizeof(r->clients); i++) {
      if(r->clients[i] != 255) this->json.endEvent(r->clients[i]);
    }
  }
  xSemaphoreGiveRecursive(g_sockMutex);
}
void SocketEmitter::drainDeferred() {
  // Tâche principale exclusivement (appelée depuis loop(), sous g_sockMutex) : c'est le seul endroit
  // où le contenu composé ailleurs atteint sockWs.
  for(uint8_t i = 0; i < SOCK_DEFER_SLOTS; i++) {
    sock_defer_slot_t *slot = &g_deferSlots[i];
    if(slot->state != SOCK_SLOT_READY) continue;
    if(slot->room >= 0 && slot->room < SOCK_MAX_ROOMS) {
      room_t *r = &this->rooms[slot->room];
      for(uint8_t c = 0; c < sizeof(r->clients); c++) {
        if(r->clients[c] != 255) slot->json.sendComposed(r->clients[c]);
      }
    }
    else slot->json.sendComposed(slot->num);
    slot->owner = nullptr;
    slot->state = SOCK_SLOT_FREE;   // libération : l'emplacement redevient disponible
  }
}
uint8_t SocketEmitter::connectedClients() {
  uint8_t n = 0;
  for(uint8_t i = 0; i < SOCK_MAX_CLIENTS; i++)
    if(g_slotId[i]) n++;
  return n;
}
uint8_t SocketEmitter::activeClients(uint8_t room) {
  if(room < SOCK_MAX_ROOMS) return this->rooms[room].activeClients();
  return 0;
}
// L'état initial part par petits paquets : envoyé d'un bloc, il resterait en file jusqu'à
// l'acquittement (~1,5 Ko par équipement à 15 télécommandes liées) et dépasserait
// WS_MAX_QUEUED_MESSAGES, qui ferme le client.
#define SOCK_INIT_QUEUE 4
void SocketEmitter::initClients() {
  for(uint8_t num = 0; num < SOCK_MAX_CLIENTS; num++) {
    while(g_initStep[num]) {
      AsyncWebSocketClient *c = sockClient(num);
      if(!c) { g_initStep[num] = 0; break; }
      if(c->queueLen() >= SOCK_INIT_QUEUE) break;
      uint8_t step = g_initStep[num]++;
      if(step == 1) settings.emitSockets(num);
      else if(step - 2 < SOMFY_MAX_SHADES) {
        SomfyShade *shade = &somfy.shades[step - 2];
        if(shade->getShadeId() != 255) shade->emitState(num);
      }
      else if(step - 2 == SOMFY_MAX_SHADES) FwInfo::emit(num);
      else {
        net.emitSockets(num);
        g_initStep[num] = 0;
      }
      wdtReset();
    }
  }
}
void SocketEmitter::end() {
  xSemaphoreTakeRecursive(g_sockMutex, portMAX_DELAY);
  sockWs.closeAll();
  for(uint8_t i = 0; i < SOCK_MAX_ROOMS; i++)
    this->rooms[i].clear();
  xSemaphoreGiveRecursive(g_sockMutex);
}
void SocketEmitter::disconnect() {
  xSemaphoreTakeRecursive(g_sockMutex, portMAX_DELAY);
  sockWs.closeAll();
  xSemaphoreGiveRecursive(g_sockMutex);
}
void SocketEmitter::wsEvent(AsyncWebSocket *server, AsyncWebSocketClient *client, AwsEventType type, void *arg, uint8_t *data, size_t len) {
  switch(type) {
    case WS_EVT_CONNECT: {
      int8_t num = -1;
      portENTER_CRITICAL(&g_deferMux);
      for(uint8_t i = 0; i < SOCK_MAX_CLIENTS; i++) {
        if(g_slotId[i]) continue;
        g_slotId[i] = client->id();
        num = i;
        break;
      }
      portEXIT_CRITICAL(&g_deferMux);
      if(num < 0) { client->close(); break; }
      client->setCloseClientOnQueueFull(true);
      client->keepAlivePeriod(20);
      IPAddress ip = client->remoteIP();
      DBG_PRINTF("Socket [%d] Connected from %d.%d.%d.%d\n", num, ip[0], ip[1], ip[2], ip[3]);
      client->text("Connected");
      portENTER_CRITICAL(&g_deferMux);
      g_authedClients |= (1u << num);
      g_pendingDisconnect &= ~(1u << num);
      g_initStep[num] = 1;
      portEXIT_CRITICAL(&g_deferMux);
      break;
    }
    case WS_EVT_DISCONNECT: {
      int8_t num = sockSlotOf(client->id());
      if(num < 0) break;
      DBG_PRINTF("Socket [%d] Disconnected!\n", num);
      for(uint8_t i = 0; i < SOCK_MAX_ROOMS; i++) sockEmit.rooms[i].leave(num);
      portENTER_CRITICAL(&g_deferMux);
      g_slotId[num] = 0;
      g_initStep[num] = 0;
      g_authedClients &= ~(1u << num);
      g_pendingDisconnect &= ~(1u << num);
      portEXIT_CRITICAL(&g_deferMux);
      break;
    }
    case WS_EVT_DATA: {
      AwsFrameInfo *info = (AwsFrameInfo *)arg;
      if(!info->final || info->index != 0 || info->len != len || info->opcode != WS_TEXT) break;
      int8_t num = sockSlotOf(client->id());
      // Un emplacement révoqué n'a aucune commande à donner -- en particulier pas "join:0", qui
      // ouvre le flux des trames RF brutes (adresse + code tournant).
      if(num < 0 || !sockClientAuthorized(num)) break;
      char msg[16];
      size_t n = len < sizeof(msg) - 1 ? len : sizeof(msg) - 1;
      memcpy(msg, data, n);
      msg[n] = 0x00;
      if(strncmp(msg, "join:", 5) == 0) {
        uint8_t roomNum = atoi(&msg[5]);
        DBG_PRINTF("Client %d joining room %u\n", num, roomNum);
        if(roomNum < SOCK_MAX_ROOMS) sockEmit.rooms[roomNum].join(num);
      }
      else if(strncmp(msg, "leave:", 6) == 0) {
        uint8_t roomNum = atoi(&msg[6]);
        DBG_PRINTF("Client %d leaving room %u\n", num, roomNum);
        if(roomNum < SOCK_MAX_ROOMS) sockEmit.rooms[roomNum].leave(num);
      }
      else if(strcmp(msg, "ping") == 0) client->text("pong");
      break;
    }
    default:
      break;
  }
}
