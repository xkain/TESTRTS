// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2023 Robert Strouse <https://github.com/rstrouse>
// SPDX-FileCopyrightText: 2026 xkain <https://github.com/xkain>
// Additional terms under AGPL-3.0 section 7(b): see LICENSE.ADDITIONAL-TERMS
#include <WiFi.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <esp_task_wdt.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include "ConfigSettings.h"
#include "MQTT.h"
#include "somfy/Somfy.h"
#include "somfy/RadioJobs.h"
#include "Schedule.h"
#include "NetManager.h"
#include "Utils.h"

WiFiClient tcpClient;
PubSubClient mqttClient(tcpClient);

#define MQTT_MAX_RESPONSE 2048
static char g_content[MQTT_MAX_RESPONSE];

extern ConfigSettings settings;
extern SomfyShadeController somfy;
extern NetManager net;
extern ScheduleController schedule;
extern rebootDelay_t rebootDelay;

// Protège mqttClient / g_content / le tampon statique de makeTopic() contre les accès concurrents :
// les handlers Web appellent mqtt.publish() (via shade->emitCommand()) depuis async_tcp pendant que
// net.loop() -> mqtt.loop() continue sur la tâche principale. Récursif car connect()/publishDisco()
// et les surcharges numériques de publish() s'appellent entre elles depuis la MÊME tâche.
// Contrairement à SocketEmitter (verrou tenu à travers l'appelant), chaque méthode ici est autonome :
// un RAII (MqttLockGuard) suffit, retours anticipés compris.
static SemaphoreHandle_t g_mqttMutex = xSemaphoreCreateRecursiveMutex();
struct MqttLockGuard {
  MqttLockGuard() { xSemaphoreTakeRecursive(g_mqttMutex, portMAX_DELAY); }
  ~MqttLockGuard() { xSemaphoreGiveRecursive(g_mqttMutex); }
};

const char* MQTTClass::makeTopic(const char* topic) {
  static char top[128];
  // Le repli d'origine, quand le topic racine était vide, publiait ET S'ABONNAIT à la racine du
  // courtier : `shades/+/target/set` devenait alors un topic global, que n'importe quel autre
  // client du courtier pouvait écrire pour piloter les équipements -- l'inverse exact de ce à quoi
  // sert ce champ. MQTTSettings garantit désormais un topic racine non vide (contrôlé à la
  // saisie, comblé à l'enregistrement comme au chargement) ; ce comblement-ci n'est qu'une
  // ceinture de sécurité pour un chemin d'écriture qui aurait été oublié.
  if(settings.MQTT.rootTopic[0] == '\0') settings.MQTT.ensureRootTopic();
  snprintf(top, sizeof(top), "%s/%s", settings.MQTT.rootTopic, topic);
  return top;
}

bool MQTTClass::begin() { MqttLockGuard lock; this->suspended = false; return true; }
bool MQTTClass::end() { MqttLockGuard lock; this->suspended = true; this->disconnect(); return true; }

bool MQTTClass::loop() {
  MqttLockGuard lock;
  if(settings.MQTT.enabled && !rebootDelay.reboot && !this->suspended && !mqttClient.connected()) {
    wdtReset();
    if(net.connected()) this->connect();
  }
  wdtReset();
  if(settings.MQTT.enabled) mqttClient.loop();
  if(settings.MQTT.enabled && mqttClient.connected()) {
    uint32_t ip = (uint32_t)settings.IP.ip;
    if(ip != this->pubIp) {
      this->publish("ipAddress", settings.IP.ip.toString().c_str(), true);
      this->pubIp = ip;
    }
    if((uint32_t)(millis() - this->lastUptimePub) >= 60000) {
      this->lastUptimePub = millis();
      this->publish("uptime", (uint32_t)(millis() / 1000), true);
    }
  }
  return true;
}

void MQTTClass::receive(const char *topic, byte* payload, uint32_t length) {
  wdtReset();

  if(!topic || !payload) return;
  uint16_t len = strlen(topic);
  // Sans ce contrôle, un topic vide donne `ndx = (uint16_t)(0 - 1)` = 65535 et la remontée
  // ci-dessous part lire 64 Ko en aval du tampon du courtier avant de retomber sur un '/'.
  // Une trame PUBLISH sans nom de topic est invalide au sens du protocole, mais elle arrive
  // jusqu'ici telle quelle : c'est le courtier (ou ce qui se fait passer pour lui) qui la
  // fournit, pas nous.
  if(len == 0) return;
  uint16_t ndx = len - 1;
  uint8_t slashes = 0;
  while(ndx > 0 && slashes < 4) {
    if(topic[ndx] == '/') slashes++;
    if(slashes < 4) ndx--;
  }

  char entityType[10], entityId[5], command[32], value[11];
  auto extract = [&](char* dest, size_t dlen) {
    while(ndx < len && topic[ndx] == '/') ndx++;
    size_t i = 0;
    while(ndx < len && topic[ndx] != '/' && i < dlen - 1) dest[i++] = topic[ndx++];
    dest[i] = '\0';
  };

  extract(entityType, sizeof(entityType));
  extract(entityId, sizeof(entityId));
  extract(command, sizeof(command));

  size_t vlen = (length < sizeof(value) - 1) ? length : sizeof(value) - 1;
  memcpy(value, payload, vlen);
  value[vlen] = '\0';
  // atoi() rend 0 sur tout ce qu'il ne sait pas lire, sans le dire. Publier "ON", "open" ou une
  // charge utile vide sur `shades/N/target/set` faisait donc partir l'équipement à la position 0
  // -- grand ouvert -- au lieu d'être ignoré : le pire comportement possible pour une commande
  // mal formée. strtol() plus contrôle que TOUTE la chaîne a été consommée (espaces de fin
  // tolérés, certains clients MQTT en ajoutent) : ce qui n'est pas un entier n'est plus une
  // commande.
  char *endp = nullptr;
  long lval = strtol(value, &endp, 10);
  while(*endp == ' ' || *endp == '\t' || *endp == '\r' || *endp == '\n') endp++;
  if(endp == value || *endp != '\0') return;
  // Les bornes par commande sont posées plus bas ; ce premier écrêtage évite seulement qu'un
  // entier hors plage int déborde à la conversion.
  int val = (int)constrain(lval, -1000L, 1000L);

  if(strcmp(entityType, "shades") == 0) {
    SomfyShade* shade = somfy.getShadeById(atoi(entityId));
    if (shade) {
      // Écrêtage explicite de chaque commande : la valeur vient du réseau, et les setters en
      // aval supposent tous une plage déjà validée.
      if(strcmp(command, "target") == 0) radioJobs.shadeTarget(shade->getShadeId(), shade->transformPosition(constrain(val, 0, 100)));
      else if(strcmp(command, "tiltTarget") == 0) radioJobs.shadeTiltTarget(shade->getShadeId(), constrain(val, 0, 100));
      else if(strcmp(command, "direction") == 0) {
        radioJobs.shadeCommand(shade->getShadeId(), val < 0 ? somfy_commands::Up : val > 0 ? somfy_commands::Down : somfy_commands::My);
      }
      // -1 est la valeur conventionnelle "pas de position My definie", d'ou la borne basse.
      else if(strcmp(command, "mypos") == 0) shade->setMyPosition(constrain(val, -1, 100));
      else if(strcmp(command, "myTiltPos") == 0) shade->setMyPosition(shade->myPos, constrain(val, -1, 100));
      else if(strcmp(command, "sunFlag") == 0) radioJobs.shadeCommand(shade->getShadeId(), val > 0 ? somfy_commands::SunFlag : somfy_commands::Flag);
      else if(strcmp(command, "position") == 0) {
        shade->target = shade->currentPos = shade->transformPosition((float)constrain(val, 0, 100));
        shade->emitState();
      }
      else if(strcmp(command, "tiltPosition") == 0) {
        shade->tiltTarget = shade->currentTiltPos = (float)constrain(val, 0, 100);
        shade->emitState();
      }
      else if(strcmp(command, "sunny") == 0) radioJobs.shadeSensor(shade->getShadeId(), -1, constrain(val, 0, 1), shade->repeats);
      else if(strcmp(command, "windy") == 0) radioJobs.shadeSensor(shade->getShadeId(), constrain(val, 0, 1), -1, shade->repeats);
    }
  }
  else if(strcmp(entityType, "groups") == 0) {
    SomfyGroup* group = somfy.getGroupById(atoi(entityId));
    if (group) {
      if(strcmp(command, "direction") == 0) {
        radioJobs.groupCommand(group->getGroupId(), val < 0 ? somfy_commands::Up : val > 0 ? somfy_commands::Down : somfy_commands::My);
      }
      // `Flag` fait p_sunFlag(false) et `SunFlag` fait p_sunFlag(true) (cf. SomfyDispatch.cpp), et
      // l'appareil PUBLIE `sunFlag: 1` quand le drapeau est actif (cf. SomfyExpose.cpp) : publier 1
      // sur groups/<id>/sunFlag/set doit donc envoyer SunFlag, pas Flag -- sinon le suivi soleil se
      // désactive, et une domotique qui relit 1 puis le réécrit à l'identique inverse l'état du groupe.
      else if(strcmp(command, "target") == 0) radioJobs.groupTarget(group->getGroupId(), (float)constrain(val, 0, 100), -1.0f);
      else if(strcmp(command, "sunFlag") == 0) radioJobs.groupCommand(group->getGroupId(), val > 0 ? somfy_commands::SunFlag : somfy_commands::Flag);
      else if(strcmp(command, "sunny") == 0) radioJobs.groupSensor(group->getGroupId(), -1, constrain(val, 0, 1), group->repeats);
      else if(strcmp(command, "windy") == 0) radioJobs.groupSensor(group->getGroupId(), constrain(val, 0, 1), -1, group->repeats);
    }
  }
  else if(strcmp(entityType, "home") == 0) {
    if(strcmp(command, "direction") == 0) {
      uint8_t roomId = (uint8_t)atoi(entityId);
      radioJobs.homeCommand(val < 0 ? somfy_commands::Up : val > 0 ? somfy_commands::Down : somfy_commands::My, roomId == 0 ? 255 : roomId);
    }
  }
  else if(strcmp(entityType, "schedules") == 0) {
    if(strcmp(command, "enabled") == 0) {
      uint8_t id = (uint8_t)atoi(entityId);
      bool found = false;
      schedule.lock();
      ScheduleRule *rule = schedule.getScheduleById(id);
      if(rule) {
        found = true;
        bool en = (val > 0);
        if(rule->enabled != en) {
          rule->enabled = en;
          rule->lastTriggeredMinuteKey = -1;
          rule->verifyAttemptsLeft = 0;
          schedule.isDirty = true;
        }
      }
      schedule.unlock();
      if(found) schedule.markMqttDirty(id);
    }
  }
  wdtReset();
}

bool MQTTClass::connect() {
  MqttLockGuard lock;
  wdtReset();
  if(mqttClient.connected()) return true;
  if(!settings.MQTT.enabled || this->suspended || ((int32_t)(millis() - this->lastConnect) < 10000)) return false;

  // Identifiant client de l'utilisateur s'il en a saisi un (certains courtiers indexent leurs
  // ACL dessus), sinon repli sur une valeur dérivée du MAC : unique par appareil, donc deux
  // boîtiers sur le même courtier ne se déconnectent jamais l'un l'autre.
  if(settings.MQTT.clientId[0] != '\0')
    strlcpy(this->clientId, settings.MQTT.clientId, sizeof(this->clientId));
  else {
    uint64_t mac = ESP.getEfuseMac();
    snprintf(this->clientId, sizeof(this->clientId), "client-%08x%08x", (uint32_t)((mac >> 32) & 0xFFFFFFFF), (uint32_t)(mac & 0xFFFFFFFF));
  }

  mqttClient.setServer(settings.MQTT.hostname, settings.MQTT.port);
  // MQTT_SOCKET_TIMEOUT vaut 15 SECONDES par
  // défaut dans PubSubClient (cf. PubSubClient.h) -- très exactement le seuil de panique
  // d'esp_task_wdt_init(). Or mqttClient.connect() ci-dessous ET mqttClient.loop() (appelé depuis
  // MQTTClass::loop(), donc depuis NetManager::loop(), donc sur la tâche principale) attendent leurs
  // octets à hauteur de ce plafond, sans que rien ne nourrisse le chien de garde pendant l'attente
  // : un courtier qui cesse de répondre en plein échange fait donc redémarrer l'appareil. Le reset
  // posé AVANT l'appel dans MQTTClass::loop() ne protège de rien, l'attente ayant lieu après.
  // 2 s : très au-dessus d'un aller-retour courtier normal (quelques ms sur un réseau local), et
  // assez bas pour qu'un courtier muet soit abandonné bien avant le watchdog. Posé ici plutôt que
  // dans begin() pour être réappliqué à chaque reconnexion, quel que soit le chemin emprunté.
  mqttClient.setSocketTimeout(2);
  // Horodatage posé AVANT la tentative, et non plus seulement en cas de succès. Avec l'ancien
  // ordre, `lastConnect` restait à 0 tant qu'aucune connexion n'avait jamais abouti : la garde des
  // 10 s ci-dessus ne bloquait donc rien et loop() relançait un connect() à CHAQUE tour de la
  // boucle principale, chacun coûtant jusqu'à setSocketTimeout(2) plus la résolution DNS. Courtier
  // éteint = tâche principale bloquée l'essentiel du temps, donc RF, planification et suivi de
  // position d'autant retardés -- exactement le motif "réseau bloquant sur loopTask" déjà corrigé
  // ailleurs, manqué sur ce site.
  this->lastConnect = millis();
  if(mqttClient.connect(this->clientId, settings.MQTT.username, settings.MQTT.password, makeTopic("status"), 0, true, "offline")) {
    this->publish("status", "online", true);
    this->publish("ipAddress", settings.IP.ip.toString().c_str(), true);
    this->publish("host", settings.hostname, true);
    this->publish("firmware", settings.fwVersion.name, true);
    this->publish("serverId", settings.serverId, true);
    this->publish("mac", net.mac, true);
    this->pubIp = (uint32_t)settings.IP.ip;
    this->publish("uptime", (uint32_t)(millis() / 1000), true);
    this->lastUptimePub = millis();
    somfy.publish();
    schedule.markMqttResync();

    this->subscribe("shades/+/target/set");
    this->subscribe("shades/+/tiltTarget/set");
    this->subscribe("shades/+/direction/set");
    this->subscribe("shades/+/mypos/set");
    this->subscribe("shades/+/myTiltPos/set");
    this->subscribe("shades/+/sunFlag/set");
    this->subscribe("shades/+/sunny/set");
    this->subscribe("shades/+/windy/set");
    this->subscribe("shades/+/position/set");
    this->subscribe("shades/+/tiltPosition/set");
    this->subscribe("groups/+/direction/set");
    this->subscribe("groups/+/target/set");
    this->subscribe("groups/+/sunFlag/set");
    this->subscribe("groups/+/sunny/set");
    this->subscribe("groups/+/windy/set");
    this->subscribe("schedules/+/enabled/set");
    this->subscribe("home/+/direction/set");

    mqttClient.setCallback(MQTTClass::receive);
    // Une reconnexion réussie doit réarmer le diagnostic ci-dessous, sans quoi un courtier qui
    // retombe plus tard sur la MÊME erreur resterait silencieux.
    this->lastConnState = MQTT_CONNECTED;
    return true;
  }
  // Échec DIAGNOSTIQUÉ : un simple `return false` laisserait l'utilisateur avec l'erreur socket du
  // coeur ESP32 ("connect(): socket error on fd 51, errno: 104"), qui ne dit ni l'hôte visé, ni le
  // port, ni le motif MQTT -- impossible de distinguer un courtier injoignable d'identifiants
  // refusés sans instrumenter le firmware.
  //
  // mqttClient.state() porte précisément cette information (cf. PubSubClient.h) : -2 = la connexion
  // TCP elle-même a échoué (mauvais hôte/port, courtier éteint, pare-feu, ou listener TLS répondant
  // à un client en clair -- ce firmware ne fait QUE du MQTT non chiffré), -4 = le courtier
  // a accepté la connexion mais n'a pas répondu à temps, 4 = identifiants refusés, 5 = non
  // autorisé.
  //
  // Émis une seule fois par MOTIF, pas à chaque tentative : la boucle réessaie toutes les 10 s,
  // et répéter la même ligne indéfiniment noierait le journal série -- c'est justement ce qui rend
  // l'erreur socket du coeur difficile à exploiter.
  int st = mqttClient.state();
  if(st != this->lastConnState) {
    this->lastConnState = st;
    Serial.printf("MQTT: connection to %s:%u failed (state=%d)%s\n",
      settings.MQTT.hostname, (unsigned)settings.MQTT.port, st,
      (st == MQTT_CONNECT_FAILED) ? " -- host/port unreachable or broker expecting TLS (not supported)" :
      (st == MQTT_CONNECTION_TIMEOUT) ? " -- no answer from the broker" :
      (st == MQTT_CONNECT_BAD_CREDENTIALS) ? " -- credentials refused" :
      (st == MQTT_CONNECT_UNAUTHORIZED) ? " -- not authorized by the broker" : "");
  }
  return false;
}

bool MQTTClass::disconnect() {
  MqttLockGuard lock;
  if(mqttClient.connected()) {
    this->unsubscribe("shades/+/target/set");
    this->unsubscribe("shades/+/direction/set");
    this->unsubscribe("shades/+/tiltTarget/set");
    this->unsubscribe("shades/+/mypos/set");
    this->unsubscribe("shades/+/myTiltPos/set");
    this->unsubscribe("shades/+/sunFlag/set");
    this->unsubscribe("groups/+/direction/set");
    this->unsubscribe("shades/+/sunny/set");
    this->unsubscribe("shades/+/windy/set");
    this->unsubscribe("shades/+/position/set");
    this->unsubscribe("shades/+/tiltPosition/set");
    this->unsubscribe("groups/+/direction/set");
    this->unsubscribe("groups/+/target/set");
    this->unsubscribe("groups/+/sunFlag/set");
    this->unsubscribe("groups/+/sunny/set");
    this->unsubscribe("groups/+/windy/set");
    this->unsubscribe("schedules/+/enabled/set");
    this->unsubscribe("home/+/direction/set");
    mqttClient.disconnect();
  }
  this->pubIp = 0;
  return true;
}

bool MQTTClass::subscribe(const char *topic) {
  MqttLockGuard lock;
  if(!mqttClient.connected()) return false;
  wdtReset();
  return mqttClient.subscribe(makeTopic(topic));
}

bool MQTTClass::unsubscribe(const char *topic) {
  MqttLockGuard lock;
  if(!mqttClient.connected()) return false;
  return mqttClient.unsubscribe(makeTopic(topic));
}

bool MQTTClass::publish(const char *topic, const char *payload, bool retain) {
  MqttLockGuard lock;
  if(!mqttClient.connected()) return false;
  wdtReset();
  return mqttClient.publish(makeTopic(topic), payload, retain);
}

bool MQTTClass::unpublish(const char *topic) {
  MqttLockGuard lock;
  if(!mqttClient.connected()) return false;
  wdtReset();
  return mqttClient.publish(makeTopic(topic), (const uint8_t *)"", 0, true);
}

bool MQTTClass::publish(const char *topic, uint32_t val, bool retain) { MqttLockGuard lock; itoa(val, g_content, 10); return this->publish(topic, g_content, retain); }
bool MQTTClass::publish(const char *topic, uint8_t val, bool retain) { MqttLockGuard lock; itoa(val, g_content, 10); return this->publish(topic, g_content, retain); }
bool MQTTClass::publish(const char *topic, uint16_t val, bool retain) { MqttLockGuard lock; itoa(val, g_content, 10); return this->publish(topic, g_content, retain); }
bool MQTTClass::publish(const char *topic, int8_t val, bool retain) { MqttLockGuard lock; itoa(val, g_content, 10); return this->publish(topic, g_content, retain); }
bool MQTTClass::publish(const char *topic, bool val, bool retain) { return this->publish(topic, val ? "true" : "false", retain); }

bool MQTTClass::publishBuffer(const char *topic, uint8_t *data, uint16_t len, bool retain, bool absolute) {
  MqttLockGuard lock;
  if(!mqttClient.connected()) return false;
  wdtReset();
  mqttClient.beginPublish(absolute ? topic : makeTopic(topic), len, retain);
  mqttClient.write(data, len);
  return mqttClient.endPublish();
}

// Les fiches de découverte sont ABSOLUES : elles vivent sous le préfixe de Home Assistant
// (`homeassistant/...`), pas sous le topic racine de cet appareil. Elles passaient pourtant par
// makeTopic() comme tout le reste, et partaient donc sur `<racine>/homeassistant/cover/N/config`
// -- un endroit où Home Assistant ne regarde jamais.
//
// Le défaut était latent tant que le topic racine pouvait rester vide : makeTopic() rendait alors
// le topic nu, et la fiche atterrissait au bon endroit par accident. Depuis que MQTTSettings
// garantit un topic racine non vide, il n'y a plus d'accident heureux : la découverte était cassée
// pour tout le monde. C'est le prix caché d'un correctif de sécurité, et il ne s'est vu que sur un
// relevé du courtier.
void MQTTClass::discoDevice(JsonObject &obj) {
  char buf[128];
  JsonObject dobj = obj.createNestedObject("device");
  dobj["hw_version"] = settings.fwVersion.name;
  dobj["name"] = settings.hostname;
  dobj["mf"] = "xkain";
  dobj["model"] = "ESPSomfy-RTS MQTT";
  JsonArray arrids = dobj.createNestedArray("identifiers");
  snprintf(buf, sizeof(buf), "mqtt_espsomfyrts_%s", settings.serverId);
  arrids.add(buf);
  snprintf(buf, sizeof(buf), "%s/status", settings.MQTT.rootTopic);
  obj["availability_topic"] = buf;
  obj["payload_available"] = "online";
  obj["payload_not_available"] = "offline";
}
bool MQTTClass::publishDisco(const char *topic, JsonObject &obj, bool retain) {
  MqttLockGuard lock;
  size_t n = serializeJson(obj, g_content, sizeof(g_content));
  // Tronquée, la fiche serait un JSON invalide chez le courtier : mieux vaut ne rien publier.
  if(n >= sizeof(g_content) - 1) {
    Serial.printf("[MQTT] discovery config %s too large (%u bytes), not published\n", topic, (unsigned)n);
    return false;
  }
  bool ok = this->publishBuffer(topic, (uint8_t *)g_content, n, retain, true);
  // Purge de l'ancienne forme préfixée du MÊME topic. unpublishDisco() ne couvre que les fiches
  // qu'on efface -- l'autre famille, un volet supprimé -- jamais celle qu'on vient de publier :
  // la fiche héritée de la famille courante resterait donc chez le courtier pour toujours, et
  // Home Assistant verrait la même entité deux fois si son préfixe de découverte venait à changer.
  // Un message vide sur un topic sans rétention ne coûte rien chez le courtier.
  if(mqttClient.connected()) mqttClient.publish(makeTopic(topic), (const uint8_t *)"", 0, true);
  return ok;
}
bool MQTTClass::unpublishDisco(const char *topic) {
  MqttLockGuard lock;
  if(!mqttClient.connected()) return false;
  wdtReset();
  bool ok = mqttClient.publish(topic, (const uint8_t *)"", 0, true);
  // Et l'ancienne forme préfixée, que les installations mises à jour portent encore : le firmware
  // ne publiera plus jamais là, donc plus rien ne l'effacerait. Un message vide sur un topic sans
  // rétention ne coûte rien -- même raisonnement que l'alias `SunSensor` de SomfyExpose.cpp.
  mqttClient.publish(makeTopic(topic), (const uint8_t *)"", 0, true);
  return ok;
}

bool MQTTClass::connected() { MqttLockGuard lock; return settings.MQTT.enabled && mqttClient.connected(); }
