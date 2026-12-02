// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2023 Robert Strouse <https://github.com/rstrouse>
// SPDX-FileCopyrightText: 2026 xkain <https://github.com/xkain>
// Additional terms under AGPL-3.0 section 7(b): see LICENSE.ADDITIONAL-TERMS
#ifndef SOMFY_H
#define SOMFY_H
#include "ConfigSettings.h"
#include "web/WResp.h"
#include <atomic>
// Couche radio (protocole RTS bas niveau + pilote CC1101), extraite dans ses propres en-têtes ;
// ce fichier ne garde que le modèle de domaine (Room/Remote/Shade/Group/ShadeController) qui en
// dépend (radio_proto/somfy_commands/somfy_frame_t comme types de champs, Transceiver comme
// membre de SomfyShadeController).
#include "SomfyRadioCodec.h"
#include "SomfyRadioDriver.h"

#define SOMFY_MAX_SHADES 32
#define SOMFY_MAX_GROUPS 16
#define SOMFY_MAX_LINKED_REMOTES 15
// Places 1..7 à leur position historique dans shades.cfg, 8..15 en fin de bloc 27.
#define SOMFY_LEGACY_LINKED_REMOTES 7
// Littéral et non une soustraction : check_config_layout.py ne résout que les #define numériques.
#define SOMFY_EXTRA_LINKED_REMOTES 8
static_assert(SOMFY_LEGACY_LINKED_REMOTES + SOMFY_EXTRA_LINKED_REMOTES == SOMFY_MAX_LINKED_REMOTES,
  "places liées");
#define SOMFY_MAX_GROUPED_SHADES 32
#define SOMFY_MAX_FAVS 6
#define SOMFY_MAX_ROOMS 32
#define SOMFY_MAX_REPEATERS 7
#define SOMFY_MAX_LISTENERS 14
#define SOMFY_MAX_REMOTE_NAMES 32

#define SECS_TO_MILLIS(x) ((x) * 1000)
#define MINS_TO_MILLIS(x) SECS_TO_MILLIS((x) * 60)

#define SOMFY_SUN_TIMEOUT MINS_TO_MILLIS(2)
#define SOMFY_NO_SUN_TIMEOUT MINS_TO_MILLIS(20)

#define SOMFY_WIND_TIMEOUT SECS_TO_MILLIS(2)
#define SOMFY_NO_WIND_TIMEOUT MINS_TO_MILLIS(12)
#define SOMFY_NO_WIND_REMOTE_TIMEOUT SECS_TO_MILLIS(30)

// Répétitions de trame pour les commandes qui doivent tenir un appui long : apprentissage My
// (SETMY_REPEATS) et bascule tilt/euromode (TILT_REPEATS). Partagées ici parce que SomfyDispatch.cpp
// et SomfyPositioning.cpp s'en servent tous les deux.
#define SETMY_REPEATS 35
#define TILT_REPEATS 15
// L'appui long sur Prog de l'assistant de groupe en demande 40 ; au-delà, une salve occuperait
// la tâche appelante plus de 6 s.
#define MAX_TX_REPEATS 40

// Enums du modèle de domaine (par opposition à radio_proto/somfy_commands, propres au protocole
// radio et déplacés dans SomfyRadioCodec.h) : restent ici, avec les classes qui les utilisent.
enum class group_types : byte {
  channel = 0x00
};
enum class shade_types : byte {
  roller = 0x00,
  blind = 0x01,
  ldrapery = 0x02,
  awning = 0x03,
  shutter = 0x04,
  garage1 = 0x05,
  garage3 = 0x06,
  rdrapery = 0x07,
  cdrapery = 0x08,
  drycontact = 0x09,
  drycontact2 = 0x0A,
  lgate = 0x0B,
  cgate = 0x0C,
  rgate = 0x0D,
  lgate1 = 0x0E,
  cgate1 = 0x0F,
  rgate1 = 0x10
};
enum class tilt_types : byte {
  none = 0x00,
  tiltmotor = 0x01,
  integrated = 0x02,
  tiltonly = 0x03,
  euromode = 0x04
};
// Valeurs reçues du réseau ou relues d'un fichier : hors domaine -> défaut, jamais un cast aveugle.
inline shade_types toShadeType(uint8_t v) { return v <= static_cast<uint8_t>(shade_types::rgate1) ? static_cast<shade_types>(v) : shade_types::roller; }
inline tilt_types toTiltType(uint8_t v) { return v <= static_cast<uint8_t>(tilt_types::euromode) ? static_cast<tilt_types>(v) : tilt_types::none; }
inline radio_proto toRadioProto(uint8_t v) {
  switch(v) {
    case 0x00: case 0x01: case 0x02: case 0x08: case 0x09: return static_cast<radio_proto>(v);
    default: return radio_proto::RTS;
  }
}
enum class somfy_flags_t : byte {
    SunFlag = 0x01,
    SunSensor = 0x02,
    DemoMode = 0x04,
    Windy = 0x10,
    Sunny = 0x20,
    SimMy = 0x80
};
enum class gpio_flags_t : byte {
  LowLevelTrigger = 0x01
};
// Mode de sortie d'un interrupteur (shade_types::drycontact et drycontact2). Deux comportements
// existaient déjà dans le firmware mais accrochés au PROTOCOLE -- GP_Relay maintenait le contact,
// GP_Remote le relâchait après `repeats * 200` ms (cf. SomfyGpio.cpp) -- là où personne n'allait
// les chercher, et sans aucun équivalent en RTS. Le comportement devient une propriété de
// l'équipement, déclarable quel que soit le protocole.
// En RTS la trame émise ne change PAS : c'est le suivi d'état qui suit, `currentPos` retombant
// seul en mode impulsion au lieu de rester verrouillé. C'est une DÉCLARATION sur le récepteur
// (« le mien est configuré en impulsion »), pas une commande.
// Bornes de la durée d'impulsion. Le plancher écarte une valeur trop courte pour qu'un relais
// mécanique colle ; le plafond évite qu'une saisie aberrante laisse un contact fermé une minute.
#define SWITCH_PULSE_MIN_MS 50
#define SWITCH_PULSE_MAX_MS 10000
enum class switch_output_t : byte {
  latching = 0x00,
  pulse = 0x01
};
// Vocabulaire d'état affiché. Un relais pilote des choses qui ne se racontent pas avec les mêmes
// mots -- une lampe est allumée, un portail ouvert, une pompe en marche -- et aucun couple unique
// ne convenait à tous. Purement de présentation : côté interface tout passe par un point unique,
// shadeStateLabel() dans 70-somfy.js.
enum class switch_vocab_t : byte {
  onOff = 0x00,       // Marche / Arrêt
  litUnlit = 0x01,    // Allumé / Éteint
  openClosed = 0x02,  // Ouvert / Fermé
  activeIdle = 0x03   // Actif / Inactif
};

class SomfyRoom {
  public:
    uint8_t roomId = 0;
    char name[21] = "";
    int8_t sortOrder = 0;
    void clear();
    bool save();
    bool fromJSON(JsonObject &obj);
    void toJSON(JsonFormatter &json);
    void emitState(const char *evt = "roomState");
    void emitState(uint8_t num, const char *evt = "roomState");
    void publish();
    void unpublish();
    static void unpublish(uint8_t id);
};

class SomfyRemote {
  // These sizes for the data have been
  // confirmed.  The address is actually 24bits
  // and the rolling code is 16 bits.
  protected:
    char m_remotePrefId[11] = "";
    uint32_t m_remoteAddress = 0;
  public:
    radio_proto proto = radio_proto::RTS;
    uint8_t gpioFlags = 0;
    int8_t gpioDir = 0;
    uint8_t gpioUp = 0;
    uint8_t gpioDown = 0;
    uint8_t gpioMy = 0;
    uint32_t gpioRelease = 0;
    somfy_frame_t lastFrame;
    bool flipCommands = false;
    // Éclat du témoin à chaque commande envoyée à CET équipement / CE groupe. Champ dédié et non un
    // bit libre de `flags` : SomfyGroup::updateFlags() recalcule cet octet intégralement depuis les
    // équipements membres, ce qui effacerait silencieusement une préférence de groupe rangée là.
    bool ledFeedback = false;
    // Télécommande virtuelle choisie, identifiant d'un pack (../audit/CONTRAT-TELECOMMANDES-v1.md).
    // Vide = celle que l'interface déduit du type. Le firmware ne fait que la garder.
    char remoteModel[33] = "";
    bool setRemoteModel(const char *id);
    uint16_t lastRollingCode = 0;
    uint8_t flags = 0;
    uint8_t bitLength = 0;
    uint8_t repeats = 1;
    virtual void markSent(somfy_commands cmd) {}
    virtual void touchSent() {}
    virtual bool isLastCommand(somfy_commands cmd);
    char *getRemotePrefId() {return m_remotePrefId;}
    virtual void toJSON(JsonFormatter &json);
    virtual void setRemoteAddress(uint32_t address);
    virtual uint32_t getRemoteAddress();
    virtual uint16_t getNextRollingCode();
    virtual uint16_t setRollingCode(uint16_t code);
    bool hasSunSensor();
    bool simMy();
    void setSunSensor(bool bHasSensor);
    void setSimMy(bool bSimMy);
    virtual void sendCommand(somfy_commands cmd);
    virtual void sendCommand(somfy_commands cmd, uint8_t repeat, uint8_t stepSize = 0);
    void sendSensorCommand(int8_t isWindy, int8_t isSunny, uint8_t repeat);
    void repeatFrame(uint8_t repeat);
    virtual uint16_t p_lastRollingCode(uint16_t code);
    somfy_commands transformCommand(somfy_commands cmd);
    virtual void triggerGPIOs(somfy_frame_t &frame);
   
};
// Écoutée, jamais émise : hors de SomfyRemote, dont l'outillage d'émission (lastFrame, gpio*...)
// portait une place à 80 octets au lieu de 12, multipliés par 32 x SOMFY_MAX_LINKED_REMOTES.
class SomfyLinkedRemote {
  protected:
    uint32_t m_remoteAddress = 0;
  public:
    // Dernier RSSI (dBm) reçu, tenu à jour en RAM à chaque trame valide (cf. SomfyShade::processFrame).
    // -128 (INT8_MIN) = aucune trame reçue depuis le boot.
    static const int8_t RSSI_UNKNOWN = -128;
    uint32_t lastRxMs = 0;
    // Affiché, jamais comparé : RAM seulement. Une clé NVS par place saturait la NVS à 15 places.
    uint16_t lastRollingCode = 0;
    int8_t lastRssi = RSSI_UNKNOWN;
    // Ce que le courtier MQTT détient pour remotes/N/rssi ; 127 = jamais publié.
    int8_t pubRssi = 127;
    void setRemoteAddress(uint32_t address) { this->m_remoteAddress = address; }
    uint32_t getRemoteAddress() { return this->m_remoteAddress; }
    void setRollingCode(uint16_t code) { this->lastRollingCode = code; }
    int32_t lastRxAgo();
    void toJSON(JsonFormatter &json);
};
struct SomfyLastSent {
  uint32_t ms = 0;
  somfy_commands cmd = somfy_commands::My;
  void mark(somfy_commands c) { this->ms = millis() | 1; this->cmd = c; }
  void touch() { this->ms = millis() | 1; }
  int32_t ago() const { return this->ms ? (int32_t)((millis() - this->ms) / 1000) : -1; }
};
class SomfyShade : public SomfyRemote {
  protected:
    uint8_t shadeId = 255;
    // millis()-based timestamps: kept at 32 bits to match millis()'s own wraparound modulus
    // (~49.7 days). Widening these to 64 bits would silently break the unsigned-subtraction
    // rollover-safe comparisons used against them (curTime - this->xxx), since the subtraction
    // would then wrap at 2^64 instead of at the 2^32 boundary millis() itself wraps at.
    uint32_t moveStart = 0;
    uint32_t tiltStart = 0;
    uint32_t noSunStart = 0;
    uint32_t sunStart = 0;
    uint32_t windStart = 0;
    uint32_t windLast = 0;
    uint32_t noWindStart = 0;
    bool noSunDone = true;
    bool sunDone = true;
    bool windDone = true;
    bool noWindDone = true;
    float startPos = 0.0f;
    float startTiltPos = 0.0f;
    bool settingMyPos = false;
    bool settingPos = false;
    bool settingTiltPos = false;
    volatile bool txHold = false;
    uint32_t awaitMy = 0;
  public:
    SomfyLastSent lastSent;
    void markSent(somfy_commands cmd) override { this->lastSent.mark(cmd); }
    void touchSent() override { this->lastSent.touch(); }
    uint8_t roomId = 0;
    int8_t sortOrder = 0;
    bool flipPosition = false;
    shade_types shadeType = shade_types::roller;
    tilt_types tiltType = tilt_types::none;
    #ifdef USE_NVS
    void load();
    #endif
    float currentPos = 0.0f;
    float currentTiltPos = 0.0f;
    int8_t lastMovement = 0;
    int8_t direction = 0; // 0 = stopped, 1=down, -1=up.
    int8_t tiltDirection = 0; // 0=stopped, 1=clockwise, -1=counter clockwise
    float target = 0.0f;
    float tiltTarget = 0.0f;
    float myPos = -1.0f;
    float myTiltPos = -1.0f;
    uint8_t favPos[SOMFY_MAX_FAVS] = {25, 50, 75, 255, 255, 255};
    uint8_t favTilt[SOMFY_MAX_FAVS] = {25, 50, 75, 255, 255, 255};
    SomfyLinkedRemote linkedRemotes[SOMFY_MAX_LINKED_REMOTES];
    bool paired = false;
    int8_t validateJSON(JsonObject &obj);
    void toJSONRef(JsonFormatter &json);
    // Variante masquable du format allégé : il sert les `linkedShades` d'un groupe, donc il
    // traverse lui aussi le document de découverte.
    void toJSONRef(JsonFormatter &json, bool secrets);
    int8_t fromJSON(JsonObject &obj);
    void toJSON(JsonFormatter &json) override;
    // Variante masquable : `secrets = false` met `remoteAddress` et `lastRollingCode` à 0 et vide
    // `linkedRemotes`, sans jamais retirer de clé (cf. SomfySerialize.cpp). C'est ce couple qui
    // permet de forger une trame RTS valide et de piloter les équipements en contournant le PIN. La
    // surcharge à un argument délègue ici avec secrets = true : un seul corps de sérialisation,
    // deux divergeraient tôt ou tard.
    void toJSON(JsonFormatter &json, bool secrets);
    
    char name[21] = "";
    void setShadeId(uint8_t id) { shadeId = id; }
    uint8_t getShadeId() { return shadeId; }
    uint32_t upTime = 10000;
    uint32_t downTime = 10000;
    // Remplace l'ancien champ unique tiltTime (asymétrie montée/descente du tilt non réglable,
    // cf. retour utilisateur issue #33 : "the tilt takes a slight different amount of time with
    // each direction which can also not be set right now"). tiltTimeUp = temps pour ramener les
    // lames à plat (tiltDirection < 0), tiltTimeDown = temps pour les fermer (tiltDirection > 0) --
    // même correspondance que upTime/downTime pour la translation. Migration depuis un fichier de
    // config v26 ou antérieur : voir ConfigFile.cpp (les deux valeurs héritent de l'ancien tiltTime).
    uint32_t tiltTimeUp = 7000;
    uint32_t tiltTimeDown = 7000;
    // Zone morte de translation (issue #40) : sur beaucoup d'installations, une fin de course basse
    // "physique" fait que le moteur tourne encore quelques secondes APRÈS que le bas du tablier s'est
    // posé : les lames se tassent, la position ne change plus. À la remontée, elles se détassent
    // AVANT que le bas ne décolle. C'est une seule zone morte mécanique, au bas de la course, mais elle
    // est traversée dans les deux sens.
    //   slackDown : fin de la descente, position déjà à 100 % pendant que le moteur finit.
    //   slackUp   : début de la montée, position figée à 100 % tant que le jeu n'est pas repris --
    //               appliqué UNIQUEMENT si le mouvement part de la butée basse (cf. checkMovement).
    // upTime/downTime gardent leur sens : course moteur complète, butée à butée. La course UTILE
    // (celle qui est mappée sur 0-100 %) en est déduite. 0 = comportement d'avant l'issue #40, au
    // bit près : c'est la valeur par défaut, et aucune migration n'est nécessaire.
    uint32_t slackUp = 0;
    uint32_t slackDown = 0;
    // Course UTILE : la portion de la course moteur qui déplace réellement l'équipement, donc la
    // seule qui se mappe sur 0-100 %. Tout calcul qui convertit un TEMPS en POURCENTAGE doit passer
    // par ici -- pas seulement checkMovement(), mais aussi les commandes par pas de SomfyDispatch,
    // qui déduisent un incrément de position d'une durée de pas. Plancher à 1 ms : une config
    // incohérente (zone morte >= temps de course) ne doit jamais produire de division par zéro.
    // Les gardes `if(upTime == 0) return;` des appelants, elles, portent toujours sur la valeur
    // brute : elles signifient "pas de temps de course configuré", ce qui reste une autre question.
    uint32_t usefulUpTime() const { return this->upTime > this->slackUp ? this->upTime - this->slackUp : 1; }
    uint32_t usefulDownTime() const { return this->downTime > this->slackDown ? this->downTime - this->slackDown : 1; }
    // Vitesse variable d'un tablier enroulé : instant du passage à mi-course, chronométré depuis
    // le départ du moteur (butée basse pour upMidTime, haute pour downMidTime). 0 = linéaire.
    uint32_t upMidTime = 0;
    uint32_t downMidTime = 0;
    // Pour tiltType::integrated, ordre tilt/translation par sens de mouvement -- true = incliner
    // d'abord puis translater (comportement historique, seul modélisé jusqu'ici). Certains moteurs
    // (issue #33, remote 80 bits) font l'inverse à la fermeture : ils translatent d'abord et
    // n'inclinent qu'une fois en butée. Quand le flag est à false pour un sens donné, checkMovement()
    // (SomfyPositioning.cpp) prend naturellement le même chemin que pour un tiltType::tiltmotor
    // classique : translation normale, puis stop + moveToTiltTarget() une fois la position atteinte.
    bool tiltFirstOnOpen = true;
    bool tiltFirstOnClose = true;
    uint16_t stepSize = 100;
    // Interrupteurs uniquement (drycontact, drycontact2) ; ignorés par tous les autres types.
    // Les valeurs par défaut reconduisent exactement le comportement d'avant leur introduction :
    // contact maintenu, et 200 ms qui étaient la durée figée de GP_Remote à `repeats` = 1.
    switch_output_t outputMode = switch_output_t::latching;
    uint16_t pulseTime = 200;
    switch_vocab_t stateVocab = switch_vocab_t::onOff;
    // Étapes de mise en service faites, un bit par étape (SETUP_BIT de 72-setup.js). Le badge
    // « à finir » de la carte vient de l'écart avec ce que le type demande.
    uint8_t setupSteps = 0;
    // Échéance de réouverture en mode impulsion. Purement d'exécution : jamais écrite dans
    // shades.cfg, un contact au repos étant le seul état qu'il ait un sens de retrouver au
    // redémarrage.
    uint32_t pulseExpires = 0;
    // Courbure de course dérivée des temps de mi-course. Écrite par loopTask seule (checkMovement),
    // recalculée quand la signature des temps change : async_tcp n'écrit que les entrées.
    float curveUp = 0.0f;
    float curveDown = 0.0f;
    uint32_t curveSig = 0xFFFFFFFFu;
    bool save();
    bool isIdle();
    bool isInGroup();
    void checkMovement();
    void processFrame(somfy_frame_t &frame, bool internal = false);
    void processInternalCommand(somfy_commands cmd, uint8_t repeat = 1);
    void setTiltMovement(int8_t dir);
    void setMovement(int8_t dir);
    void setTarget(float target);
    bool isAtTarget();
    bool isToggle();
    bool supportsMyPosition();
    void moveToTarget(float pos, float tilt = -1.0f);
    void moveToTiltTarget(float target);
    void sendTiltCommand(somfy_commands cmd);
    void sendCommand(somfy_commands cmd);
    void sendCommand(somfy_commands cmd, uint8_t repeat, uint8_t stepSize = 0);
    bool isLastCommand(somfy_commands cmd) override;
    // 0, ou -19 quand les SOMFY_MAX_LINKED_REMOTES places sont prises.
    int8_t linkRemote(uint32_t remoteAddress, uint16_t rollingCode = 0);
    bool unlinkRemote(uint32_t remoteAddress);
    void emitState(const char *evt = "shadeState");
    void emitState(uint8_t num, const char *evt = "shadeState");
    void emitCommand(somfy_commands cmd, const char *source, uint32_t sourceAddress, const char *evt = "shadeCommand");
    void emitCommand(uint8_t num, somfy_commands cmd, const char *source, uint32_t sourceAddress, const char *evt = "shadeCommand");
    void setMyPosition(int8_t pos, int8_t tilt = -1);
    static void setFavorites(uint8_t *dst, JsonArray arr);
    bool learnMyPosition(int8_t pos, int8_t tilt = -1);
    void moveToMyPosition();
    void processWaitingFrame();
    void publish();
    void unpublish();
    static void unpublish(uint8_t id);
    static void unpublish(uint8_t id, const char *topic);
    void publishState();
    // Émetteur UNIQUE des topics dérivés de `flags` (`sunFlag`, `sunny`, `windy`), appelé aussi
    // bien par publishState() que par publishMovementState() : cette logique ne doit PAS vivre
    // uniquement dans publishState(), qui n'est atteinte qu'à l'enregistrement d'un équipement et
    // à la connexion au courtier -- sinon un changement de drapeau en cours de vie (capteur
    // soleil/vent, commande d'une télécommande, MQTT) ne remonterait jamais.
    // Publie ce que publishState() publiait, aux mêmes conditions : `sunFlag`/`sunny` seulement
    // si hasSunSensor() (et retirés sinon), `windy` toujours. `hasSunSensor()` lisant le bit
    // SunSensor du MÊME octet `flags`, une bascule de ce bit passe naturellement par ici.
    void publishFlags();
    // Publication MQTT des six topics qui bougent pendant un mouvement, plus les drapeaux.
    // Appelée à chaque tour de SomfyShadeController::loop(), elle compare l'état courant à ce qui
    // a RÉELLEMENT été publié et n'émet que la différence -- même principe que les masques de
    // SomfyExpose.cpp : ne jamais supposer ce que le courtier détient, le retenir.
    void publishMovementState();
    // Ce que le courtier détient pour ces six topics. -2 = jamais publié : transformPosition()
    // rend -1..100 et les directions valent -1..1, la valeur est donc hors de toute plage réelle.
    // Rafraîchi par publishState(), qui republie ces mêmes topics à l'enregistrement d'un équipement
    // et à la connexion au courtier.
    int8_t pubPosition = -2;
    int8_t pubTarget = -2;
    int8_t pubDirection = -2;
    int8_t pubTiltPosition = -2;
    int8_t pubTiltTarget = -2;
    int8_t pubTiltDirection = -2;
    // Ce que le courtier détient pour les topics dérivés de `flags`. int16_t et non uint8_t : il
    // faut une sentinelle « jamais publié » hors de la plage d'un uint8_t, soit 0..255. -1 la joue.
    int16_t pubFlags = -1;
    // Horodatage de la dernière publication de position, pour l'étranglement pendant un mouvement.
    uint32_t lastMqttMove = 0;
    uint32_t lastMqttRssi = 0;
    // Places dont le courtier peut détenir des topics retenus (bit i = place i+1), toutes au boot :
    // seules celles-là sont effacées, au lieu de 4 messages par place vide à chaque connexion.
    uint16_t pubRemoteSlots = 0xFFFF;
    void publishRemotes();
    void publishRemoteState();
    void publishRemoteDisco(uint8_t slot, bool present);
    static void unpublishRemoteDisco(uint8_t id);
    void commit();
    void commitShadePosition();
    void commitTiltPosition();
    void commitMyPosition();
    void clear();
    int8_t transformPosition(float fpos);
    void setGPIOs();
    // Pose les broches de sortie d'un équipement relais ; une broche inutilisable relue d'un fichier
    // est écartée (255) au lieu de planter l'appareil au démarrage.
    void applyGpioModes();
    void triggerGPIOs(somfy_frame_t &frame);
    bool usesPin(uint8_t pin);
    // State Setters
    int8_t p_direction(int8_t dir);
    int8_t p_tiltDirection(int8_t dir);
    float p_target(float target);
    float p_tiltTarget(float target);
    float p_myPos(float pos);
    float p_myTiltPos(float pos);
    bool p_flag(somfy_flags_t flag, bool val);
    bool p_sunFlag(bool val);
    bool p_sunny(bool val);
    bool p_windy(bool val);
    float p_currentPos(float pos);
    float p_currentTiltPos(float pos);
    uint16_t p_lastRollingCode(uint16_t code);
    bool publish(const char *topic, const char *val, bool retain = false);
    bool publish(const char *topic, uint8_t val, bool retain = false);
    bool publish(const char *topic, int8_t val, bool retain = false);
    bool publish(const char *topic, uint32_t val, bool retain = false);
    bool publish(const char *topic, uint16_t val, bool retain = false);
    bool publish(const char *topic, bool val, bool retain = false);
    void publishDisco();
    void unpublishDisco();
};
class SomfyGroup : public SomfyRemote {
  protected:
    uint8_t groupId = 255;
  public:
    uint8_t roomId = 0;
    int8_t sortOrder = 0;
    group_types groupType = group_types::channel;
    int8_t direction = 0; // 0 = stopped, 1=down, -1=up.
    char name[21] = "";
    uint8_t linkedShades[SOMFY_MAX_GROUPED_SHADES];
    void setGroupId(uint8_t id) { groupId = id; }
    uint8_t getGroupId() { return groupId; }
    bool save();
    void clear();
    // fromJSON renvoie le code d'erreur (0 = accepté), plus le bool que les routes ignoraient.
    int8_t validateJSON(JsonObject &obj);
    int8_t fromJSON(JsonObject &obj);
    void toJSON(JsonFormatter &json);
    // Même variante masquable que SomfyShade, pour la même raison.
    void toJSON(JsonFormatter &json, bool secrets);
    // Scalaires seuls, sans `linkedShades` : à l'usage des émetteurs à tampon borné, cf.
    // WebChunkedJson.h.
    void toJSONHead(JsonFormatter &json, bool secrets);
    void toJSONRef(JsonFormatter &json);
    void toJSONRef(JsonFormatter &json, bool secrets);
    
    bool linkShade(uint8_t shadeId);
    bool unlinkShade(uint8_t shadeId);
    bool hasShadeId(uint8_t shadeId);
    void compressLinkedShadeIds();
    void publish();
    void unpublish();
    static void unpublish(uint8_t id);
    static void unpublish(uint8_t id, const char *topic);
    void publishState();
    void updateFlags();
    void emitState(const char *evt = "groupState");
    void emitState(uint8_t num, const char *evt = "groupState");
    void sendCommand(somfy_commands cmd);
    void sendCommand(somfy_commands cmd, uint8_t repeat, uint8_t stepSize = 0);
    void moveToTarget(float pos, float tilt = -1.0f);
    void moveTiltOnly(float tilt);
    int8_t p_direction(int8_t dir);
    // Surcharge CHAÎNE indispensable : sans elle, `publish("name", this->name, true)` compile quand
    // même, `char*` n'ayant qu'une seule conversion viable vers le reste du jeu de surcharges, la
    // conversion booléenne -- le courtier recevrait alors littéralement `groups/1/name = true`.
    bool publish(const char *topic, const char *val, bool retain = false);
    bool publish(const char *topic, uint8_t val, bool retain = false);
    bool publish(const char *topic, int8_t val, bool retain = false);
    bool publish(const char *topic, uint32_t val, bool retain = false);
    bool publish(const char *topic, uint16_t val, bool retain = false);
    bool publish(const char *topic, bool val, bool retain = false);
};
// Télécommande « écoutée » : appairée à aucun équipement du boîtier, ses appuis sont seulement
// relayés vers Home Assistant comme des évènements (bouton déclencheur d'automatisation). Indexée
// par l'adresse, pas par un id : address à 0 = emplacement libre, la capacité réelle est donc bien
// SOMFY_MAX_LISTENERS (pas de réservation façon getNextXId()). Champs rangés du plus large au plus
// étroit ; lastRssi fait passer de 32 à 36 octets (3 de remplissage en fin). Seuls address et name
// sont persistés ; le reste est l'état de réception, tenu en RAM et remis à zéro à chaque redémarrage.
struct somfy_remote_name_t {
  uint32_t address = 0;
  char name[21] = "";
};
struct somfy_listener_t {
  uint32_t address = 0;
  uint32_t lastRx = 0;      // millis() du dernier appui retenu, 0 = aucun depuis le démarrage.
  uint16_t lastRcode = 0;   // Code tournant du dernier appui retenu, sert au dédoublonnage.
  somfy_commands lastCmd = somfy_commands::Unknown0;
  char name[21] = "";
  int8_t lastRssi = SomfyLinkedRemote::RSSI_UNKNOWN; // Même sens que SomfyLinkedRemote::lastRssi.
};
static_assert(sizeof(somfy_listener_t) == 36, "somfy_listener_t : 36 octets attendus, ordre des champs à revoir");
class SomfyShadeController {
  protected:
    uint8_t m_shadeIds[SOMFY_MAX_SHADES];
    uint32_t lastCommit = 0;
    TaskHandle_t ownerTask = nullptr;   // loopTask, seul écrivain de shades.cfg (cf. commit())
  public:
    bool useNVS();
    bool isDirty = false;
    uint32_t startingAddress = 0;  // valeur réelle posée par begin(), cf. SomfyRegistry.cpp
    uint8_t getNextRoomId();
    uint8_t getNextShadeId();
    uint8_t getNextGroupId();
    // Republient les topics d'INDEX `shades` et `groups` (le tableau des identifiants existants),
    // à appeler chaque fois qu'un équipement/groupe est créé ou supprimé pendant que MQTT est
    // connecté -- ne pas les construire UNIQUEMENT dans SomfyShadeController::publish() (appelée
    // depuis MQTTClass::connect()) laisserait sinon l'index périmé jusqu'à la prochaine
    // reconnexion (`shades = []` alors que `shades/1/name` est bien publié).
    void publishShadeIndex();
    void publishGroupIndex();
    // Index `rooms`, par symétrie avec les deux ci-dessus (cf. SomfyExpose.cpp pour le reste du
    // mécanisme de publication/nettoyage MQTT).
    void publishRoomIndex();
    // Retire les fiches de découverte Home Assistant de tous les équipements. Appelée par
    // /connectmqtt avant d'appliquer des réglages qui désactivent la découverte ou en changent le
    // préfixe -- après, plus rien ne permettrait de désigner les fiches déjà publiées.
    void unpublishDisco();
    int8_t getMaxRoomOrder();
    int8_t getMaxShadeOrder();
    int8_t getMaxGroupOrder();
    uint32_t getNextRemoteAddress(uint8_t shadeId);
    // Adresses propres des équipements et des groupes, télécommandes écoutées et répéteurs (pas les
    // linkedRemotes). exceptShadeId/exceptGroupId à 255 = l'appelant n'est pas de ce type.
    bool isRemoteAddressInUse(uint32_t address, uint8_t exceptShadeId, uint8_t exceptGroupId);
    bool fixRemoteAddresses();
    SomfyShadeController();
    Transceiver transceiver;
    SomfyRoom *addRoom();
    SomfyRoom *addRoom(JsonObject &obj);
    SomfyShade *addShade();
    // `err` = code de validation, retour nul dès qu'il est non nul. Ces surcharges jetaient le
    // retour de fromJSON() : rien n'était validé à la création. Slot rendu par clear() si refus.
    SomfyShade *addShade(JsonObject &obj, int8_t &err);
    SomfyGroup *addGroup();
    SomfyGroup *addGroup(JsonObject &obj, int8_t &err);
    bool deleteRoom(uint8_t roomId);
    bool deleteShade(uint8_t shadeId);
    bool deleteGroup(uint8_t groupId);
    bool begin();
    void loop();
    void end();
    // Restauration demandée par /restore (async_tcp) et exécutée au tour suivant de loop() : le
    // modèle ne se réécrit que sur loopTask, et le redémarrage suit le commit.
    std::atomic<bool> restorePending{false};
    restore_options_t restoreOpts;
    void requestRestore(const restore_options_t &opts);
    // Même mécanisme pour /updateShadeConfig : relecture de /shades.tmp par loop(), sans redémarrage.
    std::atomic<bool> loadPending{false};
    void requestLoadShadesFile() { this->loadPending = true; }
    // Vrai si au moins un équipement est actuellement en mouvement (SomfyShade::isIdle() == false).
    // Sert de garde avant un appel réseau bloquant (fetch GitHub synchrone dans le handler HTTP,
    // cf. GitOTA/WebSystem) : le laisser s'exécuter pendant un mouvement retarderait le STOP et
    // provoquerait un dépassement de course.
    bool isAnyShadeMoving();
    void compressRepeaters();
    uint32_t repeaters[SOMFY_MAX_REPEATERS] = {0};
    // Même rang que repeaters[] : compressRepeaters() déplace les deux ensemble.
    char repeaterNames[SOMFY_MAX_REPEATERS][21] = {};
    SomfyRoom rooms[SOMFY_MAX_ROOMS];
    SomfyShade shades[SOMFY_MAX_SHADES];
    SomfyGroup groups[SOMFY_MAX_GROUPS];
    bool linkRepeater(uint32_t address);
    bool unlinkRepeater(uint32_t address);
    bool renameRepeater(uint32_t address, const char *name);
    // Noms des télécommandes liées, par ADRESSE (une même télécommande liée à deux équipements n'a
    // qu'un nom) et non par place : 32 x 25 octets au lieu de 32 x 15 x 21. Écrits par async_tcp
    // (/renameRemote) sans verrou, comme repeaterNames.
    somfy_remote_name_t remoteNames[SOMFY_MAX_REMOTE_NAMES];
    const char *remoteName(uint32_t address);
    // Faux quand la table est pleine même après avoir oublié les adresses qui ne sont plus liées.
    bool renameRemote(uint32_t address, const char *name);
    bool isLinkedRemote(uint32_t address);
    somfy_listener_t listeners[SOMFY_MAX_LISTENERS];
    void compressListeners();
    // 0 si ajoutée (ou déjà présente : son nom est alors mis à jour), sinon un code de refus pris
    // dans la table d'erreurs commune de l'interface (10-core-utils.js) : -15 adresse nulle ou hors
    // des 24 bits RTS, -16 liste pleine, -17 adresse déclarée comme répéteur, -14 adresse propre
    // d'un équipement ou d'un groupe de ce boîtier (il ne s'entend pas émettre, l'entrée serait
    // morte) -- même code et même sens que le contrôle d'unicité de SomfyShade::fromJSON.
    int8_t linkListener(uint32_t address, const char *name);
    bool unlinkListener(uint32_t address);
    // Faux si l'adresse n'est pas écoutée.
    bool renameListener(uint32_t address, const char *name);
    somfy_listener_t *findListener(uint32_t address);
    void processListenerFrame(somfy_frame_t &frame);
    void publishListenerEvent(somfy_listener_t *l, int rssi);
    void publishListenerDisco(somfy_listener_t *l);
    void unpublishListenerDisco(uint32_t address);
    void publishListeners();
    void publishHomeDisco();
    uint8_t listenerCount();
    // Premier équipement dont une télécommande liée porte cette adresse, nullptr sinon. Sert à
    // AVERTIR au scan (l'appui ferait aussi bouger cet équipement), jamais à refuser.
    SomfyShade *findShadeByLinkedRemote(uint32_t address);
    void toJSONShades(JsonFormatter &json);
    void toJSONRooms(JsonFormatter &json);
    void toJSONRepeaters(JsonFormatter &json);
    void toJSONRepeaterNames(JsonFormatter &json);
    void toJSONListener(JsonFormatter &json, somfy_listener_t *l, bool secrets);
    void toJSONListeners(JsonFormatter &json, bool secrets);
    uint8_t repeaterCount();
    uint8_t roomCount();
    uint8_t shadeCount();
    uint8_t groupCount();
    void updateGroupFlags();
    SomfyShade * getShadeById(uint8_t shadeId);
    SomfyRoom * getRoomById(uint8_t roomId);
    SomfyGroup * getGroupById(uint8_t groupId);
    SomfyShade * findShadeByRemoteAddress(uint32_t address);
    SomfyGroup * findGroupByRemoteAddress(uint32_t address);
    void sendFrame(somfy_frame_t &frame, uint8_t repeats = 0);
    void processFrame(somfy_frame_t &frame, bool internal = false);
    void emitState(uint8_t num = 255);
    void publish();
    void processWaitingFrame();
    void commit();
    // false si le filesystem est momentanément verrouillé par GitOTA (rien n'a été écrit) ou si
    // l'écriture a échoué -- /backup doit alors refuser plutôt que servir un fichier périmé.
    bool writeBackup();
    bool loadShadesFile(const char *filename);
    #ifdef USE_NVS
    bool loadLegacy();
    #endif
};

// Indique si une broche est déjà attribuée au transceiver ou à un relais d'équipement, et renseigne
// `owner` d'un libellé exploitable dans un message d'erreur. Vit ici parce que c'est le seul endroit
// qui connaît à la fois la configuration radio et les GPIO des équipements. Appelée par la validation
// d'API (WebNetwork.cpp pour le témoin, WebRadioCommands.cpp pour la radio) et par le garde-fou
// d'exécution de StatusLed.cpp.
// `includeRadio` à false ignore les six broches du transceiver : indispensable pour valider une
// NOUVELLE affectation radio, qui se détecterait sinon comme sa propre occupante.
bool somfyPinInUse(int8_t pin, const char **owner, bool includeRadio = true);

// Émet un événement socket léger ("radioActivity", corps vide) pour l'indicateur logiciel du header
// web (general.showRadioActivity côté frontend) -- pendant de statusLed.blink() pour les clients
// web, indépendant de la LED GPIO physique. Appelée SANS condition par les 4 points d'activité
// RF/mouvement (SomfyRadioDriver.cpp, SomfyPositioning.cpp) : la garde settings.showRadioActivity
// et l'anti-saturation sont internes, comme pour statusLed.blink() -- aucun test côté appelant.
void emitRadioActivity();

#endif
