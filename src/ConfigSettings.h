// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2023 Robert Strouse <https://github.com/rstrouse>
// SPDX-FileCopyrightText: 2026 xkain <https://github.com/xkain>
// Additional terms under AGPL-3.0 section 7(b): see LICENSE.ADDITIONAL-TERMS
#include <ArduinoJson.h>
#include <Arduino.h>
// EthernetSettings ne dépend plus d'<ETH.h> : cet en-tête est inclus par presque tout le projet,
// y compris des unités sans rapport avec le réseau, pour trois champs seulement -- et sur une
// puce sans EMAC (ESP32-C6), <ETH.h> du core 3.x ne fournit NI eth_clock_mode_t NI
// ETH_PHY_LAN8720 (les deux sont derrière CONFIG_ETH_USE_ESP32_EMAC), ce qui verrouillerait toute
// la base de code sur le réseau plutôt que juste dessus.
//
// Les quatre valeurs de brochage ci-dessous viennent du variant de la carte (pins_arduino.h, tiré
// par <Arduino.h>) quand il les définit -- c'est le cas du wt32-eth01, qui impose ETH_PHY_ADDR 1
// et ETH_PHY_POWER 16 ; les replis ne servent qu'aux cartes muettes sur le sujet. Recopiés ici
// car le core 3.x a supprimé les siens (présents en 2.0.17, réduits à des exemples en commentaire
// depuis).
#ifndef ETH_PHY_ADDR
#define ETH_PHY_ADDR 0
#endif
#ifndef ETH_PHY_POWER
#define ETH_PHY_POWER -1
#endif
#ifndef ETH_PHY_MDC
#define ETH_PHY_MDC 23
#endif
#ifndef ETH_PHY_MDIO
#define ETH_PHY_MDIO 18
#endif
#ifndef configsettings_h
#define configsettings_h
#include "web/WResp.h"
#include <Preferences.h>
#define FW_VERSION "v3.0.0"
// Précède FW_VERSION dans l'image : le Mode installation y lit la version du firmware installé,
// le descripteur d'application ne portant que celle d'ESP-IDF.
#define FW_VERSION_PREFIX "ESPSomfyRTS-VER/"
// Précède l'identifiant du Mode installation dans son image (empreinte de ses sources, cf.
// install/main_contract.py) : le firmware principal y lit lequel est en place.
#define FW_INSTALL_TAG "ESPSomfyRTS-INSTALL/"
// Tag GitHub dont viennent les assets de CE build : "dev" injecté par build.yaml pour la
// pré-release de développement, dont FW_VERSION (v3.0.0-<sha>) n'est pas un tag existant.
#ifndef FW_RELEASE_TAG
#define FW_RELEASE_TAG FW_VERSION
#endif

// --- Accès NVS : DEUX invariants ---
//
// 1. UNE INSTANCE `Preferences` PAR PORTÉE, jamais de global partagé. Un objet Preferences ne
//    porte qu'UN handle (`uint32_t _handle`) : un `Preferences pref;` global partagé entre 14
//    espaces de noms et utilisé depuis deux tâches qui s'exécutent réellement en parallèle sur
//    deux cœurs (loopTask pour le code tournant RF, async_tcp pour les réglages web) laisserait
//    le `pref.end()` de l'une fermer le handle que l'autre utilise (`nvs_set_u8 fail: pubDisco
//    INVALID_HANDLE`). L'API NVS d'ESP-IDF étant elle-même protégée en interne, des handles
//    distincts suffisent -- aucun verrou nécessaire. Déclarer l'instance dans la fonction qui
//    l'utilise, entre son begin() et son end().
//
// 2. TOUJOURS VÉRIFIER LE RETOUR DE put*(). Sans ce contrôle, un réglage peut échouer à se
//    persister EN SILENCE, l'interface annonçant le succès et la valeur disparaissant au
//    redémarrage suivant.
//
//    PIÈGE, à ne pas contourner naïvement : `Preferences::putString()` rend `strlen(value)`, donc
//    **0 pour une chaîne vide** -- indiscernable d'un échec, alors qu'un identifiant ou un mot de
//    passe non renseignés sont parfaitement légitimes. `nvsPutOk()` ci-dessous fait cette
//    distinction ; ne jamais tester `putString(...) > 0` directement.
[[maybe_unused]] static inline bool nvsPutOk(size_t written, const char *value) {
  return written > 0 || (value != nullptr && value[0] == '\0');
}
[[maybe_unused]] static inline bool nvsPutOk(size_t written) { return written > 0; }
// Surcharge pour les String Arduino (IPSettings::save() persiste des IPAddress::toString()).
[[maybe_unused]] static inline bool nvsPutOk(size_t written, const String &value) {
  return written > 0 || value.length() == 0;
}

// Génération de la TABLE DE PARTITION -- indépendante de FW_VERSION : une table vaut pour toutes les
// versions suivantes, qui doivent rester installables par OTA. N'incrémenter QUE si un
// partitions_*.csv change (offsets, tailles, ajout ou retrait d'une variante) : la table n'étant
// jamais réécrite par Update, la mise à jour exige alors un flash USB.
// Le détail de CHAQUE génération vit dans KNOWN_LAYOUTS (tools/check_partition_layout.py), qui est
// aussi le garde-fou de build : la compilation casse si un .csv bouge sans ce numéro.
#define FW_PARTITION_LAYOUT 6

// Marqueur que le Mode installation exige de toute image reçue : un binaire bâti pour une autre
// table (v2.x.x renommée, génération précédente) est refusé. Le firmware principal ne vérifie plus
// d'image ; c'est /loginContext qui garde ce littéral dans l'image, et check_image_header.py
// casse le build s'il venait à disparaître -- plus aucune mise à jour ne passerait.
#define _FW_STR2(x) #x
#define _FW_STR(x) _FW_STR2(x)
#define FW_IMAGE_MARKER "ESPSomfyRTS-PART/" _FW_STR(FW_PARTITION_LAYOUT) "/"
// Journalisation conditionnée par le réglage settings.enableDebugLogs (Système > Firmware >
// Diagnostic). Les messages de démarrage et les erreurs critiques gardent Serial directement ;
// tout ce qui se répète en fonctionnement normal (par requête, par tour de boucle, par trame RF...)
// passe par ces macros. Chaque unité de compilation qui les utilise doit avoir
// `extern ConfigSettings settings;` en portée.
#define DBG_PRINT(...) do { if (settings.enableDebugLogs) Serial.print(__VA_ARGS__); } while(0)
#define DBG_PRINTLN(...) do { if (settings.enableDebugLogs) Serial.println(__VA_ARGS__); } while(0)
#define DBG_PRINTF(...) do { if (settings.enableDebugLogs) Serial.printf(__VA_ARGS__); } while(0)
enum class conn_types_t : byte {
    unset = 0x00,
    wifi = 0x01,
    ethernet = 0x02,
    ethernetpref = 0x03,
    ap = 0x04
};

enum DeviceStatus {
  DS_OK = 0,
  DS_ERROR = 1,
  DS_FWUPDATE = 2
};
// Constantes symboliques pour ConfigSettings::headerMobileDisplay (stocké en uint8_t brut, comme
// ledPin, plutôt qu'en enum typé comme conn_types_t : c'est une simple liste de choix d'affichage,
// jamais comparée/castée ailleurs qu'ici et côté JSON).
enum header_mobile_display_t : uint8_t {
  HMD_ALL = 0,
  HMD_NET_ONLY = 1,
  HMD_UPTIME_ONLY = 2,
  HMD_NONE = 3
};
struct restore_options_t {
  bool settings = false;
  bool shades = false;
  bool network = false;
  bool transceiver = false;
  bool repeaters = false;
  bool listeners = false;
  bool mqtt = false;
  void fromJSON(JsonObject &obj);
};
struct appver_t {
  char name[15] = "";
  uint8_t major = 0;
  uint8_t minor = 0;
  uint8_t build = 0;
  // Élargi pour retenir un suffixe réel ("beta", "rc1", "dev"...). Sans effet sur le format de
  // configuration -- seul `fwVersion.name` est persisté, en chaîne variable (cf. ConfigFile.cpp) ;
  // cette structure n'est jamais écrite champ par champ.
  char suffix[12] = "";
  void parse(const char *ver);
  void toJSON(JsonFormatter &json);
  void toJSON(JsonSockEvent *json);
  int8_t compare(appver_t &ver);
  void copy(appver_t &ver);
};
class BaseSettings {
  public:
    bool fromJSON(JsonObject &obj);
    void toJSON(JsonFormatter &json);
    bool parseIPAddress(JsonObject &obj, const char *prop, IPAddress *);
    bool parseValueString(JsonObject &obj, const char *prop, char *dest, size_t size);
    // Comme parseValueString, mais pour les secrets (mots de passe, PIN...) : une valeur absente
    // OU vide laisse le champ inchangé. Le client ne reçoit jamais le secret existant, donc un
    // champ vide veut dire "l'utilisateur n'a rien retapé", pas "effacer le secret".
    bool parseSecretString(JsonObject &obj, const char *prop, char *dest, size_t size);
    int parseValueInt(JsonObject &obj, const char *prop, int defVal);
    double parseValueDouble(JsonObject &obj, const char *prop, double defVal);
    bool save();
    bool load();
};
class NTPSettings: BaseSettings {
  public:
    char ntpServer[65] = "pool.ntp.org";
    #if defined(HARDWARE_BOX_ETH) || defined(HARDWARE_BOX_WIFI)
    char posixZone[64] = "CET-1CEST-2,M3.5.0/02:00:00,M10.5.0/03:00:00";
    #else
    char posixZone[64] = "UTC0";
    #endif
    bool fromJSON(JsonObject &obj);
    void toJSON(JsonFormatter &json);
    bool apply();
    bool begin();
    bool save();
    bool load();
    void print();
};
class WifiSettings: BaseSettings {
  public:
    WifiSettings();
    bool roaming = false;
    bool hidden = false;
    char ssid[65] = "";
    char passphrase[65] = "";
    // Mot de passe WPA2 du point d'accès de secours (hotspot ouvert quand le Wi-Fi principal
    // échoue). VIDE par défaut, donc point d'accès ouvert : un mot de passe d'usine identique sur
    // tous les appareils n'est pas un secret, et il enferme dehors le seul utilisateur légitime --
    // celui qui vient de flasher et qui n'a lu ni le source, ni la fiche, ni le journal série.
    // L'appareil n'a de toute façon rien à protéger tant qu'il n'est pas configuré. À l'utilisateur
    // de le protéger ensuite s'il le souhaite (la page Connexion affiche l'état du point d'accès).
    // Une valeur non vide doit respecter WPA2 : 8 à 63 caractères.
    char apPassword[65] = "";
    //bool ssdpBroadcast = true;
    bool begin();
    bool fromJSON(JsonObject &obj);
    void toJSON(JsonFormatter &json);
    bool ssidExists(const char *ssid);
    void printNetworks();
    bool save();
    bool load();
    void print();
};
class EthernetSettings: BaseSettings {
  public:
    EthernetSettings();
    #if defined(HARDWARE_BOX_ETH)
    uint8_t boardType = 1; // Type 1 par défaut pour le boîtier Ethernet
    #else
    uint8_t boardType = 0; // Type 0 par défaut (Wi-Fi ou Standard)
    #endif
    // Indices de l'énumération du core, PAS les types eth_phy_type_t / eth_clock_mode_t eux-mêmes
    // (absents sur une puce sans EMAC, cf. l'en-tête de ce fichier). Convertis à l'unique endroit
    // qui en a besoin, l'appel à ETH.begin() dans NetManager::connectWired() ; persistés en un
    // octet en NVS (putChar/getChar) comme dans le fichier de configuration (writeUInt8/readUInt8),
    // où 0/0 vaut ETH_PHY_LAN8720 et ETH_CLOCK_GPIO0_IN.
    //
    // PIÈGE POUR PLUS TARD : ces indices ne sont stables que sur le core 2.x. Le core 3.x, à
    // partir d'IDF 5.4, insère ETH_PHY_GENERIC EN TÊTE de l'énumération -- ETH_PHY_LAN8720 y vaut
    // 1, pas 0. Le jour où l'ESP32 classique passera en core 3.x, la valeur enregistrée chez les
    // utilisateurs devra être translatée, et l'interface web qui envoie ces indices avec elle. Le
    // C6 n'est pas concerné : sans EMAC, aucun de ces PHY n'existe sur cette puce.
    uint8_t phyType = 0;
    uint8_t CLKMode = 0;
    int8_t phyAddress = ETH_PHY_ADDR;
    int8_t PWRPin = ETH_PHY_POWER;
    int8_t MDCPin = ETH_PHY_MDC;
    int8_t MDIOPin = ETH_PHY_MDIO;
    
    bool begin();
    bool fromJSON(JsonObject &obj);
    bool toJSON(JsonObject &obj);
    void toJSON(JsonFormatter &json);
    bool load();
    bool save();
    void print();
    bool usesPin(uint8_t pin);
};
class IPSettings: BaseSettings {
  public:
    IPSettings();
    bool dhcp = true;
    IPAddress ip;
    IPAddress subnet = IPAddress(255,255,255,0);
    IPAddress gateway = IPAddress(0,0,0,0);
    IPAddress dns1 = IPAddress(0,0,0,0);
    IPAddress dns2 = IPAddress(0,0,0,0);
    bool begin();
    bool fromJSON(JsonObject &obj);
    bool toJSON(JsonObject &obj);
    void toJSON(JsonFormatter &json);
    bool load();
    bool save();
    void print();
};
enum class security_types : byte {
  None = 0x00,
  PinEntry = 0x01,
  Password = 0x02
};
enum class security_permissions : byte {
  ConfigOnly = 0x01
};
class SecuritySettings: BaseSettings {
  public:
    security_types type = security_types::None;
    char username[33] = "";
    char password[33] = "";
    char pin[5] = "";
    uint8_t permissions = 0;
    bool begin();
    bool save();
    bool load();
    void print();
    bool toJSON(JsonObject &obj);
    void toJSON(JsonFormatter &json);
    bool fromJSON(JsonObject &obj);
};
class MQTTSettings: BaseSettings {
  public:
    bool enabled = false;
    bool pubDisco = false;
    char hostname[65] = "ESPSomfyRTS";
    // CONSTANTE, et non un champ saisissable : ce firmware ne parle QUE du MQTT en clair,
    // MQTTClass::connect() instancie un WiFiClient nu et ne consulte jamais ce champ. Le laisser
    // saisissable donnerait la certitude fausse d'une liaison chiffrée pendant que l'identifiant
    // et le mot de passe du courtier partiraient en clair -- le rendre CONSTANTE empêche cet état
    // incohérent de revenir par une autre porte (restauration d'une sauvegarde ancienne, charge
    // utile /connectmqtt forgée, valeur déjà gravée en NVS) : le compilateur refuse toute écriture,
    // plutôt qu'un garde-fou à replacer sur chaque chemin.
    //
    // Rétablir un choix suppose d'implémenter TLS côté firmware, au prix de ~34 Ko de tas retenus
    // pour toute la durée de la connexion -- à arbitrer face au budget mémoire de l'OTA (cf.
    // GIT_TLS_MIN_HEAP_BYTES). Le champ reste émis en JSON et écrit dans l'enregistrement réseau
    // de la sauvegarde : ces deux formats sont positionnels, on n'en retire pas un champ sans en
    // changer la version.
    static const char *const protocol;
    uint16_t port = 1883;
    char username[33] = "";
    char password[33] = "";
    char rootTopic[65] = "";
    char discoTopic[65] = "homeassistant";
    // Identifiant client annoncé au courtier. Vide = repli sur "client-<mac>", unique par
    // appareil. Utile quand le courtier indexe ses ACL sur cet identifiant, ou quand deux
    // boîtiers partagent le même courtier. Persisté en NVS uniquement : l'enregistrement réseau
    // de la sauvegarde (writeNetRecord) est un format binaire figé, au même titre que le nom
    // d'utilisateur et le mot de passe du courtier qui n'y figurent pas non plus.
    char clientId[65] = "";
    // Le topic racine est la SEULE chose qui délimite l'espace de noms de ce module sur le
    // courtier : c'est lui qui fait que `shades/+/target/set` n'est pas un topic global. Vide,
    // makeTopic() publiait ET s'abonnait à la racine du courtier, où n'importe quel autre
    // publieur pouvait alors piloter les équipements. Refuse aussi les jokers (`+`, `#`), qui à
    // l'abonnement élargiraient la portée au lieu de la restreindre, un `/` ou un `$` en tête
    // (niveau vide, espace réservé du courtier) et les caractères de contrôle.
    static bool isValidRootTopic(const char *topic);
    // Comble un topic racine vide par un défaut stable dérivé de l'identifiant de l'appareil.
    // Rend true si la valeur a dû être changée, pour que l'appelant sache qu'il faut la persister.
    bool ensureRootTopic();
    bool begin();
    bool save();
    bool load();
    void toJSON(JsonFormatter &json);
    bool fromJSON(JsonObject &obj);
};
// Table de correspondance avec l'ancien enum uint8_t (0=en,1=fr,2=de,3=es), conservée
// uniquement pour : la migration des anciennes valeurs NVS (ConfigSettings::load()) et la
// compatibilité binaire du format shades.cfg (ConfigFile.cpp), qui stocke toujours 1 octet.
// Le code canonique en mémoire est désormais la chaîne ISO (ConfigSettings::language).
void langIndexToCode(uint8_t idx, char *dest, size_t destSize);
uint8_t langCodeToIndex(const char *code);

class ConfigSettings: BaseSettings {
  public:
    static void printAvailHeap();
    // Liste bloc par bloc (adresse + taille + libre/alloué) du tas MALLOC_CAP_8BIT, précédée du
    // récapitulatif par région. Sert à identifier NOMMÉMENT ce qui occupe le milieu de l'unique
    // région exploitable : sur matériel réel, celle-ci (0x3ffe4350, 113840 octets) peut se
    // retrouver coupée en deux moitiés libres d'environ 41 Ko séparées par un amas de petites
    // allocations longue durée -- d'où un ESP.getMaxAllocHeap() très inférieur au total réellement
    // libre. Le diff entre un appel de RÉFÉRENCE (juste après le boot réseau, tas encore quasi
    // contigu) et un appel EN SITUATION DÉGRADÉE désigne l'amas sans ambiguïté ; c'est pour rendre
    // ce diff exploitable que les deux passent par cette même fonction, donc par un format
    // d'affichage identique au caractère près.
    // Volumineux (~140 lignes) et réservé à `enableDebugLogs` : à n'appeler que ponctuellement.
    static void dumpHeapBlocks(const char *label);
    // Traceur du point bas de la pile de la tâche async_tcp. N'imprime QUE lorsqu'un nouveau
    // minimum est atteint, en nommant le chemin qui vient de s'exécuter : un relevé absolu lu à un
    // instant quelconque ne dirait pas QUI a creusé la pile, ce qu'il faut savoir avant de réduire
    // CONFIG_ASYNC_TCP_STACK_SIZE. uxTaskGetStackHighWaterMark() étant un minimum historique
    // monotone, l'appel peut se faire après coup sans rien manquer. Naturellement silencieux
    // (quelques lignes sur toute la vie de l'appareil), donc non conditionné à enableDebugLogs.
    static void reportAsyncTcpStackLow(const char *label);
    char serverId[10] = "";
    char hostname[32] = "ESPSomfyRTS";
    char chipModel[10] = "ESP32";
    char hardwareProfile[15];
    char accentColor[8] = "#1a5fb4";
    uint8_t themeMode = 0;
    uint8_t catColors = 1;
    conn_types_t connType = conn_types_t::unset;
    appver_t fwVersion;
    appver_t appVersion;
    bool ssdpBroadcast = true;
    bool checkForUpdate = true;
    bool swShowGpio = false;
    // Active les logs de debug verbeux (trames RF envoyées, corps bruts des requêtes HTTP)
    // à chaud depuis l'UI, sans avoir à reflasher avec un #ifdef.
    bool enableDebugLogs = false;
    // LED de statut. Les profils BOX ont un câblage figé et connu : ils ignorent ces trois réglages
    // au profit des constantes de Recovery.h, pour qu'une valeur aberrante (restauration d'une
    // sauvegarde faite depuis une carte générique, par exemple) ne puisse pas éteindre ou
    // détourner la LED d'un boîtier connu-bon. Seul le profil GENERIC les lit.
    // -1 = aucune LED câblée (défaut) ; ledActiveLow inverse le niveau logique d'allumage.
    int8_t ledPin = -1;
    bool ledActiveLow = false;
    // LED ADRESSABLE (WS2812 et compatibles) plutôt qu'une simple sortie à niveau. Beaucoup de
    // cartes compactes n'ont plus que celle-là -- la Waveshare ESP32-C6-Zero en est l'exemple qui a
    // motivé ce champ : sa seule LED utilisateur est une WS2812 sur GPIO8, que digitalWrite() ne
    // commande pas. Rend ledActiveLow sans objet (une LED adressable n'a pas de polarité) ; le
    // réglage est masqué dans l'interface quand celui-ci est actif.
    bool ledAddressable = false;
    // Couleur d'activité du témoin, UNIQUEMENT pour une LED adressable -- une sortie à niveau n'a
    // pas de couleur, et l'interface masque ce réglage quand ledAddressable est faux. Format
    // #rrggbb comme accentColor, pour que <input type="color"> la serve sans conversion.
    //
    // Chaque composante est ramenée à l'échelle du témoin (LED_ADDRESSABLE_LEVEL, cf. Recovery.h)
    // par un facteur linéaire : la teinte est conservée, l'intensité relative aussi -- un rouge
    // sombre reste sombre -- et la pleine échelle, qui éblouit de près, reste hors d'atteinte.
    //
    // Le défaut reproduit EXACTEMENT le comportement d'avant ce champ : blanc sur activité. Le
    // blanc garde en outre sa propriété utile -- composantes égales, donc indifférent à l'ordre
    // des octets du pixel.
    //
    // Pas de couleur de repos : le témoin est toujours éteint au repos. Une couleur réglable
    // pouvait reprendre le bleu du démarrage et de la récupération et les rendre
    // indiscernables du fonctionnement nominal, ou égaler la couleur d'activité et effacer les
    // éclats.
    //
    // La couleur du démarrage et de la récupération n'est PAS ici : elle est câblée en dur dans
    // Recovery.h. Ce témoin-là est le seul retour disponible quand tout le reste est cassé, un
    // réglage pourrait l'éteindre.
    //
    // Comme les quatre réglages LED ci-dessus, ce champ reste hors de l'enregistrement de
    // sauvegarde (writeSettingsRecord) : il ne décrit que le matériel local.
    char ledColorActivity[8] = "#ffffff";
    // Ordre des octets du pixel : 0 = GRB (WS2812B standard, défaut), 1 = RGB. Le firmware n'a aucun
    // moyen de le DEVINER -- rien dans le protocole ne le dit, et beaucoup de cartes bon marché
    // vendues comme « WS2812 » sont en fait câblées en RGB. La Waveshare ESP32-C6-Zero en est une :
    // mesuré le 06/10/2026, un orange demandé y sortait vert.
    // Sans effet sur le blanc ni sur le bleu de récupération, qui traversent les deux ordres à
    // l'identique (cf. ledPixelWrite, Recovery.h) : seules les couleurs choisies sont concernées.
    uint8_t ledColorOrder = 0;
    // Témoin d'activité radio : clignotement bref à chaque salve émise et à chaque trame reçue.
    // Global et non filtrable -- en réception l'émetteur est souvent inconnu (télécommande du
    // voisin), un filtrage par équipement n'aurait pas de sens.
    bool ledRfBlink = false;
    // Personnalisation de l'interface (dashboard/header) -- Système > Général > Préférences.
    // Contrairement au thème, à la couleur d'accent ou aux retours haptiques/visuels (100% client,
    // cf. General.getFeedbackPrefs() côté web), ces réglages doivent survivre à un changement de
    // navigateur ou d'appareil : ils sont donc persistés côté firmware comme n'importe quel autre
    // réglage général (NVS + /setgeneral), pas en localStorage.
    // Éléments affichés dans le header en largeur mobile (<768px) : 0=tout (statut réseau +
    // uptime), 1=statut réseau seul, 2=uptime seul, 3=aucun. Constantes symboliques côté C++ :
    // header_mobile_display_t, déclaré plus haut.
    uint8_t headerMobileDisplay = 0;
    // Inverse l'ordre Gauche/Droite des colonnes Équipements/Groupes du tableau de bord en
    // largeur desktop (cf. .dashboard-split-container, data-dev/overlays.css).
    bool reverseDashboardColumns = false;
    // Colonne affichée par défaut à l'ouverture du tableau de bord en largeur mobile. Reprend
    // tel quel le vocabulaire déjà utilisé par somfy.switchMobileTab('groups'|'devices') côté
    // web pour éviter une couche de correspondance supplémentaire.
    char defaultMobileTab[8] = "groups";
    // Indicateur logiciel (point lumineux dans le header, toutes pages) d'activité radio RTS
    // (émission/réception) ou de mouvement d'un équipement/groupe -- pendant visuel de la LED
    // GPIO physique (ledRfBlink) pour les appareils qui n'en ont pas, ou en plus de celle-ci.
    bool showRadioActivity = false;
    // Témoin de mouvement des cartes du tableau de bord : halo qui respire sur la carte et icône
    // de la commande en cours accentuée (cf. data-dev/overlays.css, section « Témoin de mouvement »).
    // Activé par défaut, contrairement à showRadioActivity ci-dessus : c'est le comportement des
    // cartes, l'option sert à le retirer pour qui le trouve trop présent.
    bool showMovementIndicator = true;
    // Cartes compactes du tableau de bord : bit 0 = groupes (une ligne), bit 1 = équipements (sans scène).
    uint8_t dashCompact = 0;
    uint8_t dashOrder = 0;
    uint8_t dashLayout = 0;
    uint32_t dashHideS = 0;
    uint16_t dashHideG = 0;
    char homeName[21] = "";
    // Position géographique pour le calcul lever/coucher du soleil (cf. SunCalc). Sentinelle
    // "non configuré" : geoLat=99.0, hors plage valide -90..90 -- et non NaN, qui n'est pas un
    // nombre JSON (_fmtFloat l'intercepte désormais, cf. WResp.cpp, mais une sentinelle DANS la
    // plage des entiers reste plus simple à tester). Arrondi à 2 décimales (~1,1 km) par fromJSON()
    // avant persistance : suffisant pour un calcul à la minute, et raisonnable côté vie privée.
    float geoLat = 99.0f;
    float geoLon = 0.0f;
    bool hasGeoPosition() { return this->geoLat >= -90.0f && this->geoLat <= 90.0f; }
    void clearDashHide(bool group, uint8_t id);
    uint8_t status;
    // Code langue ISO (ex: "en", "fr") -- remplace l'ancien enum uint8_t (0=en,1=fr,2=de,3=es).
    // Voir langIndexToCode()/langCodeToIndex() pour la compatibilité binaire (shades.cfg) et la
    // migration transparente des anciennes valeurs NVS.
    #if defined(HARDWARE_BOX_ETH) || defined(HARDWARE_BOX_WIFI)
    char language[8] = "fr";
    #else
    char language[8] = "en";
    #endif
    // Langue choisie en mode AP (pas de route Internet côté ESP32), en attente de téléchargement
    // dès qu'une vraie connexion sera disponible -- cf. GitUpdater::loop()/checkPendingLang().
    // Absente du format binaire shades.cfg et de fromJSON(JsonObject&) (API générale) : c'est un
    // état transitoire de file d'attente, pas une préférence stable à sauvegarder/restaurer -- ne
    // se modifie que via /setPendingLang.
    char pendingLang[8] = "";
    // Assistant de premier démarrage (Onboarding Wizard) : true une fois terminé OU explicitement
    // ignoré par l'utilisateur -- tant que false et que l'appareil est en mode AP, le frontend
    // affiche l'assistant à la place du tableau de bord habituel (cf. /setOnboardingDone).
    bool onboardingDone = false;
    IPSettings IP;
    WifiSettings WIFI;
    EthernetSettings Ethernet;
    NTPSettings NTP;
    MQTTSettings MQTT;
    SecuritySettings Security;
    bool requiresAuth();
    bool fromJSON(JsonObject &obj);
    bool toJSON(JsonObject &obj);
    void toJSON(JsonFormatter &json);
    bool begin();
    bool save();
    bool load();
    void print();
    void emitSockets(uint8_t num);
    bool getAppVersion();
};
#endif
