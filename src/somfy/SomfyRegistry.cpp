// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2023 Robert Strouse <https://github.com/rstrouse>
// SPDX-FileCopyrightText: 2026 xkain <https://github.com/xkain>
// Additional terms under AGPL-3.0 section 7(b): see LICENSE.ADDITIONAL-TERMS
#include <Arduino.h>
#include <Preferences.h>
#include <esp_task_wdt.h>
#include "Utils.h"
#include "ConfigSettings.h"
#include "Somfy.h"
#include "ConfigFile.h"
#include "FwInfo.h"
#include "Schedule.h"
#include "RadioJobs.h"

// Cycle de vie et CRUD du contrôleur : chargement/sauvegarde du fichier de config (begin/commit/
// writeBackup/loadLegacy), création/suppression d'équipements/groupes/pièces/répéteurs, attribution
// des ids et adresses radio, et la boucle principale loop() qui fait avancer le transceiver et
// checkMovement()/setGPIOs() pour chaque équipement à chaque tour. Extrait de Somfy.cpp : c'est la
// couche "inventaire" (quels équipements/groupes/pièces existent), distincte du modèle de mouvement
// d'un équipement donné (SomfyPositioning.cpp) ou de sa sérialisation (SomfySerialize.cpp).

extern SomfyShadeController somfy;
extern ConfigSettings settings;
extern ScheduleController schedule;
extern rebootDelay_t rebootDelay;

SomfyShadeController::SomfyShadeController() {
  memset(this->m_shadeIds, 255, sizeof(this->m_shadeIds));
}
bool SomfyShadeController::useNVS() { return !(settings.appVersion.major > 1 || settings.appVersion.minor >= 4); };
bool SomfyShadeController::isAnyShadeMoving() {
  for(uint8_t i = 0; i < SOMFY_MAX_SHADES; i++) {
    if(this->shades[i].getShadeId() != 255 && !this->shades[i].isIdle()) return true;
  }
  return false;
}
SomfyShade *SomfyShadeController::findShadeByRemoteAddress(uint32_t address) {
  for(uint8_t i = 0; i < SOMFY_MAX_SHADES; i++) {
    SomfyShade &shade = this->shades[i];
    if(shade.getRemoteAddress() == address) return &shade;
    else {
      for(uint8_t j = 0; j < SOMFY_MAX_LINKED_REMOTES; j++) {
        if(shade.linkedRemotes[j].getRemoteAddress() == address) return &shade;
      }
    }
  }
  return nullptr;
}
SomfyGroup *SomfyShadeController::findGroupByRemoteAddress(uint32_t address) {
  for(uint8_t i = 0; i < SOMFY_MAX_GROUPS; i++) {
    SomfyGroup &group = this->groups[i];
    if(group.getRemoteAddress() == address) return &group;
  }
  return nullptr;
}
void SomfyShadeController::updateGroupFlags() {
  for(uint8_t i = 0; i < SOMFY_MAX_GROUPS; i++) {
    SomfyGroup *group = &this->groups[i];
    // Pas de comparaison avant/après ici : updateFlags() applique EXACTEMENT le même test et émet
    // déjà lui-même quand la somme a bougé. Le doublon envoyait deux groupState identiques par
    // groupe modifié -- du bruit sur la socket, et un piège pour tout diagnostic qui compte les
    // trames.
    if(group && group->getGroupId() != 255) group->updateFlags();
  }
}
#ifdef USE_NVS
bool SomfyShadeController::loadLegacy() {
  Preferences pref;  // instance LOCALE -- cf. l'invariant en tete de ConfigSettings.h
  TRACELN("Loading Legacy shades using NVS");
  pref.begin("Shades", true);
  pref.getBytes("shadeIds", this->m_shadeIds, sizeof(this->m_shadeIds));
  pref.end();
  for(uint8_t i = 0; i < sizeof(this->m_shadeIds); i++) {
    if(i != 0) DEBUG_SOMFY.print(",");
    DEBUG_SOMFY.print(this->m_shadeIds[i]);
  }
  DEBUG_SOMFY.println();
  sortArray<uint8_t>(this->m_shadeIds, sizeof(this->m_shadeIds));
  #ifdef DEBUG_SOMFY
  for(uint8_t i = 0; i < sizeof(this->m_shadeIds); i++) {
    if(i != 0) DEBUG_SOMFY.print(",");
    DEBUG_SOMFY.print(this->m_shadeIds[i]);
  }
  DEBUG_SOMFY.println();
  #endif

  uint8_t id = 0;
  for(uint8_t i = 0; i < sizeof(this->m_shadeIds); i++) {
    if(this->m_shadeIds[i] == id) this->m_shadeIds[i] = 255;
    id = this->m_shadeIds[i];
    SomfyShade *shade = &this->shades[i];
    shade->setShadeId(id);
    if(id == 255) {
      continue;
    }
    shade->load();
  }
  #ifdef DEBUG_SOMFY
  for(uint8_t i = 0; i < SOMFY_MAX_SHADES; i++) {
    DEBUG_SOMFY.print(this->shades[i].getShadeId());
    DEBUG_SOMFY.print(":");
    DEBUG_SOMFY.print(this->m_shadeIds[i]);
    if(i < SOMFY_MAX_SHADES - 1) DEBUG_SOMFY.print(",");
  }
  DEBUG_SOMFY.println();
  #endif
  #ifdef USE_NVS
  if(!this->useNVS()) {
    pref.begin("Shades");
    pref.putBytes("shadeIds", this->m_shadeIds, sizeof(this->m_shadeIds));
    pref.end();
  }
  #endif
  this->commit();
  return true;
}
#endif
bool SomfyShadeController::begin() {
  Preferences pref;  // instance LOCALE -- cf. l'invariant en tete de ConfigSettings.h
  // Lu ici et non dans le constructeur. `somfy` est un objet global : son constructeur s'exécute
  // avant setup(), parmi les initialiseurs statiques, dans un ordre que le langage ne garantit
  // PAS entre unités de compilation -- or ESP.getEfuseMac() appelle une méthode de `ESP`, objet
  // global d'une autre unité. C'est l'initialisation statique en ordre indéfini : sans effet
  // aujourd'hui (EspClass n'a aucun membre à initialiser), mais c'est le genre de dépendance qui
  // se paie en silence quand le framework change, et lire un registre matériel avant setup() n'a
  // de toute façon aucune raison d'être. La valeur est identique : mêmes 20 bits de la même MAC.
  this->startingAddress = ESP.getEfuseMac() & 0x0FFFFF;
  this->ownerTask = xTaskGetCurrentTaskHandle();
  // Load up all the configuration data.
  //ShadeConfigFile::getAppVersion(this->appVersion);
  Serial.printf("App Version:%u.%u.%u\n", settings.appVersion.major, settings.appVersion.minor, settings.appVersion.build);
  #ifdef USE_NVS
  if(!this->useNVS()) {  // At 1.4 we started using the configuration file.  If the file doesn't exist then booh.
    // We need to remove all the extraeneous data from NVS for the shades.  From here on out we
    // will rely on the shade configuration.
    Serial.println("No longer using NVS");
    if(ShadeConfigFile::exists()) {
      ShadeConfigFile::load(this);
    }
    else {
      this->loadLegacy();
    }
    pref.begin("Shades");
    if(pref.isKey("shadeIds")) {
      pref.getBytes("shadeIds", this->m_shadeIds, sizeof(this->m_shadeIds));
      pref.clear(); // Delete all the keys.
    }
    pref.end();
    for(uint8_t i = 0; i < sizeof(this->m_shadeIds); i++) {
      // Start deleting the keys for the shades.
      if(this->m_shadeIds[i] == 255) continue;
      char shadeKey[15];
      sprintf(shadeKey, "SomfyShade%u", this->m_shadeIds[i]);
      pref.begin(shadeKey);
      pref.clear();
      pref.end();
    }
  }
  #endif
  if(ShadeConfigFile::exists()) {
    Serial.println("shades.cfg exists so we are using that");
    ShadeConfigFile::load(this);
  }
  else {
    Serial.println("Starting clean");
    #ifdef USE_NVS
    this->loadLegacy();
    #endif
  }
  this->transceiver.begin();

  // Set the radio type for shades that have yet to be specified.
  bool saveFlag = false;
  for(uint8_t i = 0; i < SOMFY_MAX_SHADES; i++) {
    SomfyShade *shade = &this->shades[i];
    if(shade->getShadeId() != 255 && shade->bitLength == 0) {
      //Serial.printf("Setting bit length to %d\n", this->transceiver.config.type);
      shade->bitLength = this->transceiver.config.type;
      saveFlag = true;
    }
  }
  if(saveFlag) somfy.commit();
  return true;
}
void SomfyShadeController::commit() {
  // Un seul écrivain de shades.cfg : loopTask. Depuis toute autre tâche (routes HTTP sur async_tcp)
  // on ne fait que poser le drapeau ; loop() écrit au tour suivant et le redémarrage attend ce flush
  // (main.cpp). Même chose quand un téléversement tient le filesystem.
  if(xTaskGetCurrentTaskHandle() != this->ownerTask || fsLocked) { this->isDirty = true; return; }
  wdtReset(); // Make sure we don't reset inadvertently.
  ShadeConfigFile file;
  bool ok = file.begin() && file.save(this);
  ok = file.end() && ok;
  // Sur échec le drapeau reste levé : nouvel essai au tour suivant plutôt qu'une perte silencieuse.
  this->isDirty = !ok;
  this->lastCommit = millis();
  if(!ok) Serial.println("[CFG] shades.cfg not written, retrying next loop");
}
bool SomfyShadeController::writeBackup() {
  // Le verrou du filesystem est tenu par l'appelant (handleBackup), qui est l'écrivain async.
  wdtReset(); // Make sure we don't reset inadvertently.
  ShadeConfigFile file;
  bool ok = file.begin("/controller.backup", false) && file.backup(this);
  return file.end() && ok;
}
void SomfyShadeController::requestRestore(const restore_options_t &opts) {
  this->restoreOpts = opts;
  this->restorePending = true;
}
// Ces trois recherches doivent exclure les emplacements LIBRES, pas seulement comparer
// l'identifiant demandé au contenu de CHAQUE emplacement : un emplacement libre porte justement
// l'identifiant réservé qui signale le vide -- 255 pour un équipement ou un groupe (cf. les
// initialiseurs `uint8_t shadeId = 255` / `groupId = 255` dans Somfy.h, et les dizaines de tests
// `!= 255` de ce fichier), 0 pour une pièce (`roomId = 0`, cf. les tests `!= 0` plus bas).
// Sans cette exclusion, demander l'identifiant vide renverrait un POINTEUR NON NUL vers un
// emplacement non alloué, au lieu du nullptr que tous les appelants attendent -- et ils sont 56 à
// appeler ces fonctions.
// Le résultat n'est pas un plantage mais quelque chose de plus sournois : l'appelant croit avoir
// trouvé un équipement, lit un nom vide et une adresse de télécommande à zéro, et peut écrire dedans.
// Un simple `/shade?shadeId=255` suffisait à l'atteindre depuis l'extérieur.
// Le garde-fou existait déjà ailleurs pour le même motif (cf. `if(roomId == 0) return nullptr;`
// dans deleteRoom, et `if(shadeId == 255) return nullptr;` dans addShade) -- il manquait ici, au
// seul endroit qui compte vraiment puisque c'est le point d'entrée commun.
SomfyRoom * SomfyShadeController::getRoomById(uint8_t roomId) {
  if(roomId == 0) return nullptr;
  for(uint8_t i = 0; i < SOMFY_MAX_ROOMS; i++) {
    if(this->rooms[i].roomId == roomId) return &this->rooms[i];
  }
  return nullptr;
}
SomfyShade * SomfyShadeController::getShadeById(uint8_t shadeId) {
  if(shadeId == 255) return nullptr;
  for(uint8_t i = 0; i < SOMFY_MAX_SHADES; i++) {
    if(this->shades[i].getShadeId() == shadeId) return &this->shades[i];
  }
  return nullptr;
}
SomfyGroup * SomfyShadeController::getGroupById(uint8_t groupId) {
  if(groupId == 255) return nullptr;
  for(uint8_t i = 0; i < SOMFY_MAX_GROUPS; i++) {
    if(this->groups[i].getGroupId() == groupId) return &this->groups[i];
  }
  return nullptr;
}
void SomfyShadeController::compressRepeaters() {
  for(uint8_t i = 0, j = 0; i < SOMFY_MAX_REPEATERS; i++) {
    if(this->repeaters[i] != 0) {
      if(i != j) {
        this->repeaters[j] = this->repeaters[i];
        this->repeaters[i] = 0;
        memcpy(this->repeaterNames[j], this->repeaterNames[i], sizeof(this->repeaterNames[j]));
        this->repeaterNames[i][0] = '\0';
      }
      j++;
    }
  }
}
void SomfyShadeController::emitState(uint8_t num) {
  for(uint8_t i = 0; i < SOMFY_MAX_SHADES; i++) {
    SomfyShade *shade = &this->shades[i];
    if(shade->getShadeId() == 255) continue;
    shade->emitState(num);
  }
}
uint8_t SomfyShadeController::getNextShadeId() {
  // There is no shortcut for this since the deletion of
  // a shade in the middle makes all of this very difficult.
  for(uint8_t i = 1; i < SOMFY_MAX_SHADES - 1; i++) {
    bool id_exists = false;
    for(uint8_t j = 0; j < SOMFY_MAX_SHADES; j++) {
      SomfyShade *shade = &this->shades[j];
      if(shade->getShadeId() == i) {
        id_exists = true;
        break;
      }
    }
    if(!id_exists) {
      DBG_PRINT("Got next Shade Id:");
      DBG_PRINT(i);
      return i;
    }
  }
  return 255;
}
int8_t SomfyShadeController::getMaxShadeOrder() {
  int8_t order = -1;
  for(uint8_t i = 0; i < SOMFY_MAX_SHADES; i++) {
    SomfyShade *shade = &this->shades[i];
    if(shade->getShadeId() == 255) continue;
    if(order < shade->sortOrder) order = shade->sortOrder;
  }
  return order;
}
int8_t SomfyShadeController::getMaxGroupOrder() {
  int8_t order = -1;
  for(uint8_t i = 0; i < SOMFY_MAX_GROUPS; i++) {
    SomfyGroup *group = &this->groups[i];
    if(group->getGroupId() == 255) continue;
    if(order < group->sortOrder) order = group->sortOrder;
  }
  return order;
}
uint8_t SomfyShadeController::getNextGroupId() {
  // There is no shortcut for this since the deletion of
  // a group in the middle makes all of this very difficult.
  for(uint8_t i = 1; i < SOMFY_MAX_GROUPS - 1; i++) {
    bool id_exists = false;
    for(uint8_t j = 0; j < SOMFY_MAX_GROUPS; j++) {
      SomfyGroup *group = &this->groups[j];
      if(group->getGroupId() == i) {
        id_exists = true;
        break;
      }
    }
    if(!id_exists) {
      DBG_PRINT("Got next Group Id:");
      DBG_PRINT(i);
      return i;
    }
  }
  return 255;
}
uint8_t SomfyShadeController::getNextRoomId() {
  // There is no shortcut for this since the deletion of
  // a room in the middle makes all of this very difficult.
  for(uint8_t i = 1; i < SOMFY_MAX_ROOMS - 1; i++) {
    bool id_exists = false;
    for(uint8_t j = 0; j < SOMFY_MAX_ROOMS; j++) {
      SomfyRoom *room = &this->rooms[j];
      if(room->roomId == i) {
        id_exists = true;
        break;
      }
    }
    if(!id_exists) {
      DBG_PRINT("Got next room Id:");
      DBG_PRINT(i);
      return i;
    }
  }
  return 0;
}
int8_t SomfyShadeController::getMaxRoomOrder() {
  int8_t order = -1;
  for(uint8_t i = 0; i < SOMFY_MAX_ROOMS; i++) {
    SomfyRoom *room = &this->rooms[i];
    if(room->roomId == 0) continue;
    if(order < room->sortOrder) order = room->sortOrder;
  }
  return order;
}
uint8_t SomfyShadeController::repeaterCount() {
  uint8_t count = 0;
  for(uint8_t i = 0; i < SOMFY_MAX_REPEATERS; i++) {
    if(this->repeaters[i] != 0) count++;
  }
  return count;
}
uint8_t SomfyShadeController::roomCount() {
  uint8_t count = 0;
  for(uint8_t i = 0; i < SOMFY_MAX_ROOMS; i++) {
    if(this->rooms[i].roomId != 0) count++;
  }
  return count;
}
uint8_t SomfyShadeController::shadeCount() {
  uint8_t count = 0;
  for(uint8_t i = 0; i < SOMFY_MAX_SHADES; i++) {
    if(this->shades[i].getShadeId() != 255) count++;
  }
  return count;
}
uint8_t SomfyShadeController::groupCount() {
  uint8_t count = 0;
  for(uint8_t i = 0; i < SOMFY_MAX_GROUPS; i++) {
    if(this->groups[i].getGroupId() != 255) count++;
  }
  return count;
}
uint32_t SomfyShadeController::getNextRemoteAddress(uint8_t id) {
  uint32_t address = this->startingAddress + id;
  while(this->isRemoteAddressInUse(address, 255, 255)) address++;
  return address;
}
bool SomfyShadeController::isRemoteAddressInUse(uint32_t address, uint8_t exceptShadeId, uint8_t exceptGroupId) {
  if(address == 0) return false; // Sentinelle "pas d'adresse", cf. SomfyShade::clear().
  for(uint8_t i = 0; i < SOMFY_MAX_SHADES; i++) {
    if(this->shades[i].getShadeId() == 255) continue;
    if(this->shades[i].getShadeId() == exceptShadeId) continue;
    if(this->shades[i].getRemoteAddress() == address) return true;
  }
  for(uint8_t i = 0; i < SOMFY_MAX_GROUPS; i++) {
    if(this->groups[i].getGroupId() == 255) continue;
    if(this->groups[i].getGroupId() == exceptGroupId) continue;
    if(this->groups[i].getRemoteAddress() == address) return true;
  }
  for(uint8_t i = 0; i < SOMFY_MAX_LISTENERS; i++) {
    if(this->listeners[i].address == address) return true;
  }
  for(uint8_t i = 0; i < SOMFY_MAX_REPEATERS; i++) {
    if(this->repeaters[i] == address) return true;
  }
  return false;
}
// Chargement et restauration ne passent pas par validateJSON : une sauvegarde d'avant le contrôle -14
// ou éditée peut ramener un doublon. Le dernier porteur reçoit une adresse libre et repasse non
// appairé ; le premier garde la sienne, que le moteur connaît.
bool SomfyShadeController::fixRemoteAddresses() {
  bool fixed = false;
  for(int16_t i = SOMFY_MAX_SHADES + SOMFY_MAX_GROUPS - 1; i >= 0; i--) {
    SomfyShade *shade = i < SOMFY_MAX_SHADES ? &this->shades[i] : nullptr;
    SomfyRemote *r = shade ? (SomfyRemote *)shade : (SomfyRemote *)&this->groups[i - SOMFY_MAX_SHADES];
    uint8_t sid = shade ? shade->getShadeId() : 255, gid = shade ? 255 : this->groups[i - SOMFY_MAX_SHADES].getGroupId();
    if(sid == 255 && gid == 255) continue;
    uint32_t addr = r->getRemoteAddress();
    if(addr != 0 && addr <= 0xFFFFFF && !this->isRemoteAddressInUse(addr, sid, gid)) continue;
    r->setRemoteAddress(this->getNextRemoteAddress(shade ? sid : gid));
    if(shade) shade->paired = false;
    Serial.printf("[CFG] %s %u: radio ID %lu duplicated or invalid, now %lu\n", shade ? "shade" : "group", shade ? sid : gid,
      (unsigned long)addr, (unsigned long)r->getRemoteAddress());
    fixed = true;
  }
  return fixed;
}
SomfyShade *SomfyShadeController::addShade(JsonObject &obj, int8_t &err) {
  err = 0;
  uint8_t shadeId = this->getNextShadeId();
  if(shadeId == 255) return nullptr;
  SomfyShade *shade = nullptr;
  for(uint8_t i = 0; i < SOMFY_MAX_SHADES; i++) {
    if(this->shades[i].getShadeId() == 255) { shade = &this->shades[i]; break; }
  }
  if(shade) {
    // Rempli tant que l'emplacement est encore à 255 : loopTask (checkMovement, setGPIOs) l'ignore
    // et ne voit jamais un équipement à moitié rempli. L'identifiant vient en dernier.
    err = shade->fromJSON(obj);
    if(err != 0) {
      shade->clear();
      return nullptr;
    }
    shade->sortOrder = this->getMaxShadeOrder() + 1;
    shade->setShadeId(shadeId);
    this->isDirty = true;
    shade->save();
    shade->emitState("shadeAdded");
  // Index MQTT rafraîchi ici : sans cela, un ajout ou une suppression faits pendant que le
  // courtier est déjà connecté laisserait `shades`/`groups` périmés jusqu'à la reconnexion
  // suivante. No-op si MQTT est déconnecté ou désactivé.
    this->publishShadeIndex();
  }
  return shade;
}
SomfyShade *SomfyShadeController::addShade() {
  Preferences pref;  // instance LOCALE -- cf. l'invariant en tete de ConfigSettings.h
  uint8_t shadeId = this->getNextShadeId();
  // So the next shade id will be the first one we run into with an id of 255 so
  // if it gets deleted in the middle then it will get the first slot that is empty.
  // There is no apparent way around this.  In the future we might actually add an indexer
  // to it for sorting later.  The time has come so the sort order is set below.
  if(shadeId == 255) return nullptr;
  SomfyShade *shade = nullptr;
  for(uint8_t i = 0; i < SOMFY_MAX_SHADES; i++) {
    if(this->shades[i].getShadeId() == 255) { shade = &this->shades[i]; break; }
  }
  if(shade) {
    shade->setShadeId(shadeId);
    shade->sortOrder = this->getMaxShadeOrder() + 1;
    DBG_PRINTF("Sort order set to %d\n", shade->sortOrder);
    this->isDirty = true;
    #ifdef USE_NVS
    if(this->useNVS()) {
      for(uint8_t i = 0; i < sizeof(this->m_shadeIds); i++) {
        this->m_shadeIds[i] = this->shades[i].getShadeId();
      }
      sortArray<uint8_t>(this->m_shadeIds, sizeof(this->m_shadeIds));
      uint8_t id = 0;
      // This little diddy is about a bug I had previously that left duplicates in the
      // sorted array.  So we will walk the sorted array until we hit a duplicate where the previous
      // value == the current value.  Set it to 255 then sort the array again.
      // 1,1,2,2,3,3,255...
      bool hadDups = false;
      for(uint8_t i = 0; i < sizeof(this->m_shadeIds); i++) {
        if(this->m_shadeIds[i] == 255) break;
        if(id == this->m_shadeIds[i]) {
          id = this->m_shadeIds[i];
          this->m_shadeIds[i] = 255;
          hadDups = true;
        }
        else {
          id = this->m_shadeIds[i];
        }
      }
      if(hadDups) sortArray<uint8_t>(this->m_shadeIds, sizeof(this->m_shadeIds));
      pref.begin("Shades");
      pref.remove("shadeIds");
      int x = pref.putBytes("shadeIds", this->m_shadeIds, sizeof(this->m_shadeIds));
      Serial.printf("WROTE %d bytes to shadeIds\n", x);
      pref.end();
      for(uint8_t i = 0; i < sizeof(this->m_shadeIds); i++) {
        if(i != 0) Serial.print(",");
        else Serial.print("Shade Ids: ");
        Serial.print(this->m_shadeIds[i]);
      }
      Serial.println();
      pref.begin("Shades");
      pref.getBytes("shadeIds", this->m_shadeIds, sizeof(this->m_shadeIds));
      Serial.print("LENGTH:");
      Serial.println(pref.getBytesLength("shadeIds"));
      pref.end();
      for(uint8_t i = 0; i < sizeof(this->m_shadeIds); i++) {
        if(i != 0) Serial.print(",");
        else Serial.print("Shade Ids: ");
        Serial.print(this->m_shadeIds[i]);
      }
      Serial.println();
    }
    #endif
  }
  return shade;
}
bool SomfyShadeController::unlinkRepeater(uint32_t address) {
  for(uint8_t i = 0; i < SOMFY_MAX_REPEATERS; i++) {
    if(this->repeaters[i] == address) {
      this->repeaters[i] = 0;
      this->repeaterNames[i][0] = '\0';
    }
  }
  this->compressRepeaters();
  this->isDirty = true;
  return true;
}
bool SomfyShadeController::linkRepeater(uint32_t address) {
  bool bSet = false;
  for(uint8_t i = 0; i < SOMFY_MAX_REPEATERS; i++) {
    if(!bSet && this->repeaters[i] == address) bSet = true;
    else if(bSet && this->repeaters[i] == address) {
      this->repeaters[i] = 0;
      this->repeaterNames[i][0] = '\0';
    }
  }
  if(!bSet) {
    for(uint8_t i = 0; i < SOMFY_MAX_REPEATERS; i++) {
      if(this->repeaters[i] == 0) {
        this->repeaters[i] = address;
        this->repeaterNames[i][0] = '\0';
        return true;
      }
    }
  }
  // Faux seulement quand la liste est pleine et que l'adresse n'y était pas.
  return bSet;
}
// Le nom est écrit tel quel dans un champ à largeur fixe de shades.cfg (writeString) : une virgule
// ou un saut de ligne y serait lu comme la fin du champ ou de l'enregistrement. Remplacés par une
// espace plutôt que refusés -- « Terrasse, zone 3 » reste lisible.
static void setCfgName(char *dst, size_t len, const char *name) {
  strlcpyUtf8(dst, name ? name : "", len);
  for(char *p = dst; *p; p++) {
    if(*p == ',' || *p == '\n' || *p == '\r') *p = ' ';
  }
}
static void setListenerName(somfy_listener_t *l, const char *name) { setCfgName(l->name, sizeof(l->name), name); }
bool SomfyShadeController::renameRepeater(uint32_t address, const char *name) {
  if(address == 0) return false;
  for(uint8_t i = 0; i < SOMFY_MAX_REPEATERS; i++) {
    if(this->repeaters[i] == address) {
      setCfgName(this->repeaterNames[i], sizeof(this->repeaterNames[i]), name);
      this->isDirty = true;
      return true;
    }
  }
  return false;
}
bool SomfyShadeController::isLinkedRemote(uint32_t address) {
  for(uint8_t i = 0; i < SOMFY_MAX_SHADES; i++) {
    if(this->shades[i].getShadeId() == 255) continue;
    for(uint8_t j = 0; j < SOMFY_MAX_LINKED_REMOTES; j++)
      if(this->shades[i].linkedRemotes[j].getRemoteAddress() == address) return true;
  }
  return false;
}
const char *SomfyShadeController::remoteName(uint32_t address) {
  for(uint8_t i = 0; address != 0 && i < SOMFY_MAX_REMOTE_NAMES; i++)
    if(this->remoteNames[i].address == address) return this->remoteNames[i].name;
  return "";
}
bool SomfyShadeController::renameRemote(uint32_t address, const char *name) {
  if(address == 0) return false;
  somfy_remote_name_t *slot = nullptr;
  for(uint8_t i = 0; i < SOMFY_MAX_REMOTE_NAMES && !slot; i++)
    if(this->remoteNames[i].address == address) slot = &this->remoteNames[i];
  if(!name || !name[0]) {
    if(slot) { *slot = somfy_remote_name_t(); this->isDirty = true; }
    return true;
  }
  // Une place se libère quand son adresse n'est plus liée à aucun équipement.
  for(uint8_t i = 0; i < SOMFY_MAX_REMOTE_NAMES && !slot; i++) {
    uint32_t a = this->remoteNames[i].address;
    if(a == 0 || !this->isLinkedRemote(a)) slot = &this->remoteNames[i];
  }
  if(!slot) return false;
  slot->address = address;
  setCfgName(slot->name, sizeof(slot->name), name);
  this->isDirty = true;
  return true;
}
void SomfyShadeController::compressListeners() {
  for(uint8_t i = 0, j = 0; i < SOMFY_MAX_LISTENERS; i++) {
    if(this->listeners[i].address != 0) {
      if(i != j) {
        this->listeners[j] = this->listeners[i];
        this->listeners[i] = somfy_listener_t();
      }
      j++;
    }
  }
}
somfy_listener_t *SomfyShadeController::findListener(uint32_t address) {
  if(address == 0) return nullptr;
  for(uint8_t i = 0; i < SOMFY_MAX_LISTENERS; i++) {
    if(this->listeners[i].address == address) return &this->listeners[i];
  }
  return nullptr;
}
uint8_t SomfyShadeController::listenerCount() {
  uint8_t count = 0;
  for(uint8_t i = 0; i < SOMFY_MAX_LISTENERS; i++) {
    if(this->listeners[i].address != 0) count++;
  }
  return count;
}
int8_t SomfyShadeController::linkListener(uint32_t address, const char *name) {
  if(address == 0 || address > 0xFFFFFF) return -15;
  somfy_listener_t *l = this->findListener(address);
  if(l) {
    // Déjà écoutée : un nouveau scan de la même télécommande ne fait que la renommer.
    setListenerName(l, name);
    this->isDirty = true;
    return 0;
  }
  for(uint8_t i = 0; i < SOMFY_MAX_REPEATERS; i++) {
    if(this->repeaters[i] == address) return -17;
  }
  if(this->isRemoteAddressInUse(address, 255, 255)) return -14;
  for(uint8_t i = 0; i < SOMFY_MAX_LISTENERS; i++) {
    if(this->listeners[i].address == 0) {
      this->listeners[i] = somfy_listener_t();
      this->listeners[i].address = address;
      setListenerName(&this->listeners[i], name);
      this->isDirty = true;
      return 0;
    }
  }
  return -16;
}
bool SomfyShadeController::unlinkListener(uint32_t address) {
  somfy_listener_t *l = this->findListener(address);
  if(!l) return false;
  *l = somfy_listener_t();
  this->compressListeners();
  this->isDirty = true;
  return true;
}
bool SomfyShadeController::renameListener(uint32_t address, const char *name) {
  somfy_listener_t *l = this->findListener(address);
  if(!l) return false;
  setListenerName(l, name);
  this->isDirty = true;
  return true;
}
SomfyShade *SomfyShadeController::findShadeByLinkedRemote(uint32_t address) {
  if(address == 0) return nullptr;
  for(uint8_t i = 0; i < SOMFY_MAX_SHADES; i++) {
    SomfyShade *shade = &this->shades[i];
    if(shade->getShadeId() == 255) continue;
    for(uint8_t j = 0; j < SOMFY_MAX_LINKED_REMOTES; j++) {
      if(shade->linkedRemotes[j].getRemoteAddress() == address) return shade;
    }
  }
  return nullptr;
}
SomfyRoom *SomfyShadeController::addRoom(JsonObject &obj) {
  SomfyRoom *room = this->addRoom();
  if(room) {
    room->fromJSON(obj);
    room->save();
    room->emitState("roomAdded");
    // emitState() publie les topics de la pièce elle-même, mais l'index `rooms` -- comme `shades`
    // et `groups` -- doit être rafraîchi séparément ici, pas seulement à la connexion au courtier.
    // No-op si MQTT est déconnecté ou désactivé.
    this->publishRoomIndex();
  }
  return room;
}
SomfyRoom *SomfyShadeController::addRoom() {
  uint8_t roomId = this->getNextRoomId();
  // So the next room id will be the first one we run into with an id of 0 so
  if(roomId == 0) return nullptr;
  SomfyRoom *room = nullptr;
  for(uint8_t i = 0; i < SOMFY_MAX_ROOMS; i++) {
    if(this->rooms[i].roomId == 0) { room = &this->rooms[i]; break; }
  }
  if(room) {
    room->roomId = roomId;
    room->sortOrder = this->getMaxRoomOrder() + 1;
    this->isDirty = true;
  }
  return room;
}

SomfyGroup *SomfyShadeController::addGroup(JsonObject &obj, int8_t &err) {
  err = 0;
  SomfyGroup *group = this->addGroup();
  if(group) {
    err = group->fromJSON(obj);
    if(err != 0) {
      group->clear();
      this->isDirty = true;
      return nullptr;
    }
    group->save();
    group->emitState("groupAdded");
  // Index MQTT rafraîchi ici : sans cela, un ajout ou une suppression faits pendant que le
  // courtier est déjà connecté laisserait `shades`/`groups` périmés jusqu'à la reconnexion
  // suivante. No-op si MQTT est déconnecté ou désactivé.
    this->publishGroupIndex();
  }
  return group;
}
SomfyGroup *SomfyShadeController::addGroup() {
  uint8_t groupId = this->getNextGroupId();
  // So the next shade id will be the first one we run into with an id of 255 so
  // if it gets deleted in the middle then it will get the first slot that is empty.
  // There is no apparent way around this.  In the future we might actually add an indexer
  // to it for sorting later.
  if(groupId == 255) return nullptr;
  SomfyGroup *group = nullptr;
  for(uint8_t i = 0; i < SOMFY_MAX_GROUPS; i++) {
    if(this->groups[i].getGroupId() == 255) { group = &this->groups[i]; break; }
  }
  if(group) {
    group->setGroupId(groupId);
    group->sortOrder = this->getMaxGroupOrder() + 1;
    this->isDirty = true;
  }
  return group;
}
void SomfyShadeController::sendFrame(somfy_frame_t &frame, uint8_t repeat) {
  repeat = constrain(repeat, 1, MAX_TX_REPEATS);
  somfy.transceiver.beginTransmit();
  byte frm[10];
  frame.encodeFrame(frm);
  this->transceiver.sendFrame(frm, frame.bitLength == 56 ? 2 : 12, frame.bitLength);
  for(uint8_t i = 0; i < repeat; i++) {
    // For each 80-bit frame we need to adjust the byte encoding for the
    // silence.
    if(frame.bitLength == 80) frame.encode80BitFrame(&frm[0], i + 1);
    this->transceiver.sendFrame(frm, frame.bitLength == 56 ? 7 : 6, frame.bitLength);
    wdtReset();
  }
  this->transceiver.endTransmit();
}
bool SomfyShadeController::deleteShade(uint8_t shadeId) {
  Preferences pref;  // instance LOCALE -- cf. l'invariant en tete de ConfigSettings.h
  for(uint8_t i = 0; i < SOMFY_MAX_SHADES; i++) {
    if(this->shades[i].getShadeId() == shadeId) {
      shades[i].emitState("shadeRemoved");
      shades[i].unpublish();
      this->shades[i].clear();
    }
  }
  // Index MQTT rafraîchi ici : sans cela, un ajout ou une suppression faits pendant que le
  // courtier est déjà connecté laisserait `shades`/`groups` périmés jusqu'à la reconnexion
  // suivante. No-op si MQTT est déconnecté ou désactivé.
  this->publishShadeIndex();
  // Garde-fou : purge toute référence orpheline vers cet équipement dans les groupes.
  // Sans ça, un groupe qui référence encore cet id planterait au prochain
  // getShadeById() renvoyant nullptr (envoi de commande, emitState, etc.).
  for(uint8_t i = 0; i < SOMFY_MAX_GROUPS; i++) {
    if(this->groups[i].getGroupId() != 255 && this->groups[i].hasShadeId(shadeId)) {
      this->groups[i].unlinkShade(shadeId);
      this->groups[i].emitState();
    }
  }
  if(schedule.deleteSchedulesForTarget(schedule_target_t::SHADE, shadeId) > 0) schedule.commit();
  settings.clearDashHide(false, shadeId);
  #ifdef USE_NVS
  if(this->useNVS()) {
    for(uint8_t i = 0; i < sizeof(this->m_shadeIds) - 1; i++) {
      if(this->m_shadeIds[i] == shadeId) {
        this->m_shadeIds[i] = 255;
      }
    }

    //qsort(this->m_shadeIds, sizeof(this->m_shadeIds)/sizeof(this->m_shadeIds[0]), sizeof(this->m_shadeIds[0]), sort_asc);
    sortArray<uint8_t>(this->m_shadeIds, sizeof(this->m_shadeIds));

    pref.begin("Shades");
    pref.putBytes("shadeIds", this->m_shadeIds, sizeof(this->m_shadeIds));
    pref.end();
  }
  #endif
  this->commit();
  return true;
}
bool SomfyShadeController::deleteRoom(uint8_t roomId) {
  for(uint8_t i = 0; i < SOMFY_MAX_ROOMS; i++) {
    if(this->rooms[i].roomId == roomId) {
      for(uint8_t j = 0; j < SOMFY_MAX_SHADES; j++) {
        if(shades[j].roomId == roomId) {
          shades[j].roomId = 0;
          shades[j].emitState();
        }
      }
      for(uint8_t j = 0; j < SOMFY_MAX_GROUPS; j++) {
        if(groups[j].roomId == roomId) {
          groups[j].roomId = 0;
          groups[j].emitState();
        }
      }
      // ORDRE CRITIQUE, et c'est ici que la suppression d'une pièce échouait : SomfyRoom::
      // emitState() se termine par un this->publish() (cf. Somfy.cpp). Le unpublish() était
      // fait AVANT cet emitState, si bien que l'événement "roomRemoved" republiait aussitôt
      // roomId/name/sortOrder que l'on venait d'effacer -- la pièce restait visible chez le
      // courtier après sa suppression. deleteShade() et deleteGroup() font l'inverse depuis
      // toujours : émettre l'événement, PUIS retirer les topics.
      rooms[i].emitState("roomRemoved");
      rooms[i].unpublish();
      this->rooms[i].clear();
    }
  }
  this->publishRoomIndex();
  this->commit();
  return true;
}

bool SomfyShadeController::deleteGroup(uint8_t groupId) {
  for(uint8_t i = 0; i < SOMFY_MAX_GROUPS; i++) {
    if(this->groups[i].getGroupId() == groupId) {
      groups[i].emitState("groupRemoved");
      groups[i].unpublish();
      this->groups[i].clear();
    }
  }
  // Index MQTT rafraîchi ici : sans cela, un ajout ou une suppression faits pendant que le
  // courtier est déjà connecté laisserait `shades`/`groups` périmés jusqu'à la reconnexion
  // suivante. No-op si MQTT est déconnecté ou désactivé.
  this->publishGroupIndex();
  if(schedule.deleteSchedulesForTarget(schedule_target_t::GROUP, groupId) > 0) schedule.commit();
  settings.clearDashHide(true, groupId);
  this->commit();
  return true;
}

bool SomfyShadeController::loadShadesFile(const char *filename) { return ShadeConfigFile::load(this, filename); }
void SomfyShadeController::loop() {
  if(this->restorePending) {
    // Le verrou tenu le temps de relire /shades.tmp : un téléversement qui le réécrirait pendant la
    // lecture attend, et un verrou déjà pris reporte simplement l'essai au tour suivant.
    bool expected = false;
    if(fsLocked.compare_exchange_strong(expected, true)) {
      this->restorePending = false;
      bool ok = ShadeConfigFile::restore(this, "/shades.tmp", this->restoreOpts);
      fsLocked = false;
      Serial.printf("[CFG] restore %s\n", ok ? "applied" : "refused");
      this->commit();
      rebootDelay.rebootTime = millis() + 1000;
      rebootDelay.reboot = true;
    }
  }
  if(this->loadPending) {
    bool expected = false;
    if(fsLocked.compare_exchange_strong(expected, true)) {
      this->loadPending = false;
      bool ok = ShadeConfigFile::load(this, "/shades.tmp");
      fsLocked = false;
      Serial.printf("[CFG] shades.tmp %s\n", ok ? "loaded" : "refused");
      if(ok) this->commit();
    }
  }
  this->transceiver.loop();
  radioJobs.loop();
  for(uint8_t i = 0; i < SOMFY_MAX_SHADES; i++) {
    if(this->shades[i].getShadeId() != 255) {
      this->shades[i].checkMovement();
      this->shades[i].setGPIOs();
      // Publication MQTT de l'état de mouvement. Posée ici plutôt que greffée sur les appels à
      // emitState() du chemin de mouvement : quel que soit le chemin qui vient de modifier la
      // position, il est vu au tour suivant. No-op tant que rien n'a changé, et étranglée pendant
      // un mouvement (cf. SomfyExpose.cpp).
      this->shades[i].publishMovementState();
      this->shades[i].publishRemoteState();
    }
  }
  // Only commit the file once per second.
  if(this->isDirty && millis() - this->lastCommit > 1000) {
    this->commit();
  }
}
