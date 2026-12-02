// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2023 Robert Strouse <https://github.com/rstrouse>
// SPDX-FileCopyrightText: 2026 xkain <https://github.com/xkain>
// Additional terms under AGPL-3.0 section 7(b): see LICENSE.ADDITIONAL-TERMS
#include <Arduino.h>
#include <LittleFS.h>
#include <Preferences.h>
#include "ConfigFile.h"
#include "Utils.h"
#include "ConfigSettings.h"

// 26 = v2.6.2 (25 + couleur d'accentuation), 27 = v3 : les champs propres à la v3 se gardent à 27.
#define SHADE_HDR_VER 27
#define SHADE_HDR_SIZE 76
#define SHADE_REC_SIZE 524
#define GROUP_REC_SIZE 239
#define SCHEDULE_HDR_VER 1
#define SCHEDULE_REC_SIZE 79   // dayMask..enabled (60) + retries (4) + positionMode (4) + timeRef (4) + sunOffset (7)
#define ROOM_REC_SIZE 29
#define REPEATER_REC_SIZE 77
#define LISTENER_HDR_VER 1
#define LISTENER_REC_SIZE 32   // adresse (11) + nom (21)
#define REPEATER_NAME_HDR_VER 1
#define REPEATER_NAME_REC_SIZE 32   // adresse (11) + nom (21)
#define REMOTE_NAME_HDR_VER 1
#define REMOTE_NAME_REC_SIZE 32     // adresse (11) + nom (21)

extern ConfigSettings settings;
extern ScheduleController schedule;

// Point de montage distinct de celui de LittleFS ("/littlefs") : le VFS refuse deux montages au
// même chemin. Les chemins passés à open()/exists() restent relatifs ("/shades.cfg").
static fs::LittleFSFS cfgFS;
static bool cfgMounted = false;

bool CfgStore::begin() {
  // formatOnFail : après un flash USB (effacement complet), la partition est vierge et ne se monte
  // pas -- la formater est alors le seul état attendu, pas une perte.
  cfgMounted = cfgFS.begin(true, "/cfg", 4, "cfg");
  if(cfgMounted) Serial.printf("Config partition mounted (%u/%u bytes used)\n",
                               (unsigned)cfgFS.usedBytes(), (unsigned)cfgFS.totalBytes());
  else Serial.println("No config partition, configuration stays on the main file system");
  return cfgMounted;
}
bool CfgStore::mounted() { return cfgMounted; }
bool CfgStore::isConfigPath(const char *path) {
  // Par préfixe : les .bak et .tmp de ConfigFile::end() doivent rester sur le même filesystem que
  // l'original, rename() ne traverse pas les partitions.
  return path && (strncmp(path, "/shades.cfg", 11) == 0 || strncmp(path, "/schedules.cfg", 14) == 0);
}
fs::FS &CfgStore::fsFor(const char *path) {
  if(cfgMounted && isConfigPath(path)) return cfgFS;
  return LittleFS;
}

bool ConfigFile::begin(const char* filename, bool readOnly) {
  this->readOnly = readOnly;
  this->failed = false;
  this->path[0] = '\0';
  fs::FS &fs = CfgStore::fsFor(filename);
  if(readOnly) this->file = fs.open(filename, "r");
  else {
    // Jamais le fichier lui-même en "w" : une coupure en cours d'écriture laissait un fichier
    // tronqué que validate() refusait en bloc, et le commit suivant repartait d'un modèle vide.
    strlcpy(this->path, filename, sizeof(this->path));
    snprintf(this->tmpPath, sizeof(this->tmpPath), "%s.tmp", filename);
    this->file = fs.open(this->tmpPath, "w");
  }
  this->_opened = (bool)this->file;
  if(!this->_opened) {
    this->failed = true;
    Serial.printf("[CFG] opening %s refused\n", filename);
  }
  return this->_opened;
}
bool ConfigFile::end() {
  bool ok = this->_opened && !this->failed;
  if(this->isOpen()) {
    if(!this->readOnly) this->file.flush();
    this->file.close();
  }
  this->_opened = false;
  if(this->readOnly || this->path[0] == '\0') return ok;
  fs::FS &fs = CfgStore::fsFor(this->path);
  if(!ok) {
    fs.remove(this->tmpPath);
    this->path[0] = '\0';
    return false;
  }
  // Pour shades.cfg et schedules.cfg l'exemplaire précédent devient .bak (renommage = métadonnées
  // seules) avant que le temporaire prenne la place : entre les deux renommages il existe toujours
  // un fichier lisible, et le chargeur essaie l'un puis l'autre.
  if(CfgStore::isConfigPath(this->path)) {
    char bak[36];
    snprintf(bak, sizeof(bak), "%s.bak", this->path);
    if(fs.exists(this->path)) {
      fs.remove(bak);
      fs.rename(this->path, bak);
    }
  }
  else if(fs.exists(this->path)) fs.remove(this->path);
  if(!fs.rename(this->tmpPath, this->path)) {
    Serial.printf("[CFG] renaming %s refused\n", this->path);
    fs.remove(this->tmpPath);
    ok = false;
  }
  this->path[0] = '\0';
  return ok;
}
bool ConfigFile::isOpen() { return this->_opened; }
bool ConfigFile::seekChar(const char val) {
  if(!this->isOpen()) return false;
  char ch;
  do {
    ch = this->readChar('\0');
    if(ch == '\0') return false;
  } while(ch != val);
  return true;
}
bool ConfigFile::writeSeparator() {return this->writeChar(CFG_VALUE_SEP); }
bool ConfigFile::writeRecordEnd() { return this->writeChar(CFG_REC_END); }
bool ConfigFile::writeHeader() { return this->writeHeader(this->header); }
bool ConfigFile::writeHeader(const config_header_t &hdr) {
  if(!this->isOpen()) return false;
  this->writeUInt8(hdr.version);
  this->writeUInt8(hdr.length);
  this->writeUInt16(hdr.roomRecordSize);
  this->writeUInt8(hdr.roomRecords);
  this->writeUInt16(hdr.shadeRecordSize);
  this->writeUInt8(hdr.shadeRecords);
  this->writeUInt16(hdr.groupRecordSize);
  this->writeUInt8(hdr.groupRecords);
  this->writeUInt16(hdr.repeaterRecordSize);
  this->writeUInt8(hdr.repeaterRecords);
  this->writeUInt16(hdr.settingsRecordSize);
  this->writeUInt16(hdr.netRecordSize);
  this->writeUInt16(hdr.transRecordSize);
  this->writeString(settings.serverId, sizeof(hdr.serverId), CFG_REC_END);
  return true;
}
bool ConfigFile::readHeader() {
  if(!this->isOpen()) return false;
  //if(this->file.position() != 0) this->file.seek(0, SeekSet);
  DBG_PRINTF("Reading header at %u\n", this->file.position());
  this->header.version = this->readUInt8(this->header.version);
  this->header.length = this->readUInt8(0);
  if(this->header.version >= 19) {
    this->header.roomRecordSize = this->readUInt16(this->header.roomRecordSize);
    this->header.roomRecords = this->readUInt8(this->header.roomRecords);
  }
  if(this->header.version >= 13) this->header.shadeRecordSize = this->readUInt16(this->header.shadeRecordSize);
  else this->header.shadeRecordSize = this->readUInt8((uint8_t)this->header.shadeRecordSize);
  this->header.shadeRecords = this->readUInt8(this->header.shadeRecords);
  if(this->header.version > 10) {
    if(this->header.version >= 13) this->header.groupRecordSize = this->readUInt16(this->header.groupRecordSize);
    else this->header.groupRecordSize = this->readUInt8(this->header.groupRecordSize);
    this->header.groupRecords = this->readUInt8(this->header.groupRecords);
  }
  if(this->header.version >= 21) {
    this->header.repeaterRecordSize = this->readUInt16(this->header.repeaterRecordSize);
    this->header.repeaterRecords = this->readUInt8(this->header.repeaterRecords);
  }
  if(this->header.version > 13) {
    this->header.settingsRecordSize = this->readUInt16(this->header.settingsRecordSize);
    this->header.netRecordSize = this->readUInt16(this->header.netRecordSize);
    this->header.transRecordSize = this->readUInt16(this->header.transRecordSize);
    this->readString(this->header.serverId, sizeof(this->header.serverId));
  }
  DBG_PRINTF("version:%u len:%u roomSize:%u roomRecs:%u shadeSize:%u shadeRecs:%u groupSize:%u groupRecs: %u pos:%d\n", this->header.version, this->header.length, this->header.roomRecordSize, this->header.roomRecords, this->header.shadeRecordSize, this->header.shadeRecords, this->header.groupRecordSize, this->header.groupRecords, this->file.position());
  return true;
}
// Le dernier octet du tampon est RÉSERVÉ au terminateur, la boucle ne remplit que len-1
// octets. Sans ça, un champ d'EXACTEMENT len octets écrase le zéro final laissé par memset(), et
// `_rtrim()` (Utils.h) fait alors `strlen()` au-delà du tampon puis écrit des '\0' en remontant :
// débordement en lecture ET en écriture, sur un simple fichier de configuration corrompu ou forgé
// (/updateShadeConfig, restauration de sauvegarde).
//
// ATTENTION : `writeString()` pade CHAQUE champ à EXACTEMENT len-1 octets -- ce n'est pas un cas
// rare, c'est le cas NOMINAL. Un correctif qui suppose "seul un champ malformé touche cette
// limite" est FAUX et cause le bug plutôt que de le prévenir : le séparateur reste alors non
// consommé, tout le reste de l'enregistrement se décale d'un champ, et `shades.cfg` -- pourtant
// écrit correctement -- se relit comme « Invalid Shade Record Size » (équipements, groupes et
// pièces perdus au redémarrage).
//
// D'où le drainage ci-dessous : tampon plein -> on consomme jusqu'au séparateur inclus. Réaligne
// le flux ET garde la protection ci-dessus (un champ malformé plus long que le tampon est sauté
// jusqu'à son séparateur, pas débordé).
bool ConfigFile::drainToSeparator(uint8_t quotes) {
  if(!this->file) return false;
  uint8_t extra;
  while(this->file.read(&extra, 1) == 1) {
    if(extra == CFG_TOK_QUOTE) { quotes++; continue; }
    if(extra == CFG_REC_END) return true;
    // Même règle de fin que skipValue() : `quotes == 0` couvre les champs non guillemetés
    // (writeString), `quotes >= 2` les champs à longueur variable une fois refermés.
    if(extra == CFG_VALUE_SEP && (quotes >= 2 || quotes == 0)) return true;
  }
  return false;  // fin de fichier atteinte : plus rien à réaligner
}
bool ConfigFile::readString(char *buff, size_t len) {
  if(!this->file) return false;
  // len == 0 : sans ce test, `len - 1` ci-dessous déborderait vers SIZE_MAX (len est un size_t).
  if(len == 0) return false;
  memset(buff, 0x00, len);
  uint16_t i = 0;
  while(i < len - 1) {
    uint8_t val;
    if(this->file.read(&val, 1) == 1) {
      switch(val) {
        case CFG_REC_END:
        case CFG_VALUE_SEP:
          // Séparateur atteint avant le plafond : il vient d'être consommé par ce read(), le flux
          // est donc déjà positionné sur le champ suivant.
          _rtrim(buff);
          return true;
      }
      buff[i++] = val;
      if(i == len - 1) {
        _rtrim(buff);
        // Tampon plein : le séparateur n'a PAS encore été lu. Le consommer (ainsi que tout
        // dépassement d'un champ malformé), sans quoi le champ suivant démarrerait dessus.
        this->drainToSeparator();
        return true;
      }
    }
    else
      return false;
  }
  _rtrim(buff);
  return true;
}
bool ConfigFile::skipValue(size_t len) {
  if(!this->file) return false;
  uint8_t quotes = 0;
  uint8_t j = 0;
  while(j < len) {
    uint8_t val;
    j++;
    if(this->file.read(&val, 1) == 1) {
      switch(val) {
        case CFG_VALUE_SEP:
          if(quotes >= 2 || quotes == 0) return true;
          break;
        case CFG_REC_END:
          return true;
        case CFG_TOK_QUOTE:
          quotes++;
          break;
      }
    }
    else return false;
  }
  // Borne épuisée sans avoir atteint le séparateur : sans ce drainage, le champ suivant
  // démarrerait dessus. Cette fonction saute délibérément des champs, elle doit donc laisser le
  // flux exactement là où un lecteur l'aurait laissé.
  this->drainToSeparator(quotes);
  return true;
}
// Même principe que readString() ci-dessus. Ici `j` borne les octets LUS et `i` les octets ÉCRITS
// (les guillemets sont consommés sans être stockés) : i <= j, c'est donc `i` qu'il faut plafonner.
//
// readVarString() a DEUX sorties qui peuvent laisser le séparateur non consommé -- le tampon
// plein (`i == len - 1`) et la borne `j` épuisée -- chacune doit drainer jusqu'au séparateur, sans
// quoi le champ suivant démarre dessus et tout l'enregistrement se décale.
//
// Sur disque un champ vaut `"` + valeur + `"` + séparateur : le séparateur tombe à l'octet N+3
// pour une valeur de N caractères, alors que la boucle n'en lit que `len`. Pour `char
// hostname[65]`, le flux se décale donc dès 63 caractères sur un champ qui en autorise 64 -- la
// borne `j` mord à N=63, puis `i == len-1` à N=64. Même seuil pour rootTopic et discoTopic.
bool ConfigFile::readVarString(char *buff, size_t len) {
  if(!this->file) return false;
  if(len == 0) return false;
  memset(buff, 0x00, len);
  uint8_t quotes = 0;
  uint16_t i = 0;
  uint16_t j = 0;
  while(j < len) {
    uint8_t val;
    j++;
    if(this->file.read(&val, 1) == 1) {
      switch(val) {
        case CFG_VALUE_SEP:
          if(quotes >= 2) {
            _rtrim(buff);
            return true;
          }
          break;
        case CFG_REC_END:
          return true;
        case CFG_TOK_QUOTE:
          quotes++;
          continue;
      }
      buff[i++] = val;
      if(i == len - 1) {
        _rtrim(buff);
        // Tampon plein avant le guillemet fermant : réaligner sur le champ suivant.
        this->drainToSeparator(quotes);
        return true;
      }
    }
    else 
      return false;
  }
  _rtrim(buff);
  // Borne `j` épuisée sans avoir vu le séparateur : même réalignement.
  this->drainToSeparator(quotes);
  return true;
}

bool ConfigFile::writeString(const char *val, size_t len, const char tok) {
  if(!this->isOpen()) return false;
  // Symétrique du garde-fou de readString() : `slen < len - 1` compare un int à un size_t, donc
  // len == 0 ferait déborder la borne vers SIZE_MAX et la boucle de padding ci-dessous écrirait
  // sans fin. Aucun appelant ne passe 0 aujourd'hui ; la boucle ne doit pas en dépendre.
  if(len == 0) return false;
  int slen = strlen(val);
  // Tronqué à la largeur du champ : une valeur plus longue décalerait tout l'enregistrement.
  if(slen > (int)len - 1) slen = (int)len - 1;
  if(slen > 0)
    if(this->file.write((uint8_t *)val, slen) != slen) { this->failed = true; return false; }
  while(slen < (int)len - 1) {
    if(this->file.write(' ') != 1) { this->failed = true; return false; }
    slen++;
  }
  if(tok != CFG_TOK_NONE)
    return this->writeChar(tok);
  return true;
}
bool ConfigFile::writeVarString(const char *val, const char tok) {
  if(!this->isOpen()) return false;
  int slen = strlen(val);
  this->writeChar(CFG_TOK_QUOTE);
  if(slen > 0) if(this->file.write((uint8_t *)val, slen) != slen) { this->failed = true; return false; }
  this->writeChar(CFG_TOK_QUOTE);
  if(tok != CFG_TOK_NONE) return this->writeChar(tok);
  return true;
}
bool ConfigFile::writeChar(const char val) {
  if(!this->isOpen()) return false;
  if(this->file.write(static_cast<uint8_t>(val)) == 1) return true;
  this->failed = true;
  return false;
}
bool ConfigFile::writeInt8(const int8_t val, const char tok) {
  char buff[5];
  snprintf(buff, sizeof(buff), "%4d", val);
  return this->writeString(buff, sizeof(buff), tok);
}
bool ConfigFile::writeUInt8(const uint8_t val, const char tok) {
  char buff[4];
  snprintf(buff, sizeof(buff), "%3u", val);
  return this->writeString(buff, sizeof(buff), tok); 
}
bool ConfigFile::writeInt16(const int16_t val, const char tok) {
  char buff[7];
  snprintf(buff, sizeof(buff), "%6d", val);
  return this->writeString(buff, sizeof(buff), tok);
}
bool ConfigFile::writeUInt16(const uint16_t val, const char tok) {
  char buff[6];
  snprintf(buff, sizeof(buff), "%5u", val);
  return this->writeString(buff, sizeof(buff), tok);
}
bool ConfigFile::writeUInt32(const uint32_t val, const char tok) {
  char buff[11];
  snprintf(buff, sizeof(buff), "%10u", val);
  return this->writeString(buff, sizeof(buff), tok); 
}
bool ConfigFile::writeFloat(const float val, const uint8_t prec, const char tok) {
  char buff[20];
  snprintf(buff, sizeof(buff), "%*.*f", 7 + prec, prec, val);
  return this->writeString(buff, 8 + prec, tok);
}
bool ConfigFile::writeBool(const bool val, const char tok) {
  return this->writeString(val ? "true" : "false", 6, tok);
}
char ConfigFile::readChar(const char defVal) {
  uint8_t ch;
  if(this->file.read(&ch, 1) == 1) return (char)ch;
  return defVal;
}
int8_t ConfigFile::readInt8(const int8_t defVal) {
  char buff[5];
  if(this->readString(buff, sizeof(buff)))
    return static_cast<int8_t>(atoi(buff));
  return defVal;
}
uint8_t ConfigFile::readUInt8(const uint8_t defVal) {
  char buff[4];
  if(this->readString(buff, sizeof(buff)))
    return static_cast<uint8_t>(atoi(buff));
  return defVal;
}
int16_t ConfigFile::readInt16(const int16_t defVal) {
  char buff[7];
  if(this->readString(buff, sizeof(buff)))
    return static_cast<int16_t>(atoi(buff));
  return defVal;
}
uint16_t ConfigFile::readUInt16(const uint16_t defVal) {
  char buff[6];
  if(this->readString(buff, sizeof(buff)))
    return static_cast<uint16_t>(atoi(buff));
  return defVal;
}
uint32_t ConfigFile::readUInt32(const uint32_t defVal) {
  char buff[11];
  if(this->readString(buff, sizeof(buff)))
    return static_cast<uint32_t>(strtoul(buff, nullptr, 10));
  return defVal;
}
// Décimal à largeur fixe tel qu'écrit par writeFloat ("%.*f", signe, pas d'exposant) : atof tirait
// strtod et son analyseur hexadécimal, 7,2 Ko de libc pour ce seul appel.
static float parseFixedFloat(const char *s) {
  while(*s == ' ') s++;
  bool neg = false;
  if(*s == '-' || *s == '+') { neg = (*s == '-'); s++; }
  float v = 0.0f;
  while(*s >= '0' && *s <= '9') { v = v * 10.0f + (float)(*s - '0'); s++; }
  if(*s == '.') {
    s++;
    float scale = 0.1f;
    while(*s >= '0' && *s <= '9') { v += (float)(*s - '0') * scale; scale *= 0.1f; s++; }
  }
  return neg ? -v : v;
}
float ConfigFile::readFloat(const float defVal) {
  char buff[25];
  if(this->readString(buff, sizeof(buff)))
    return parseFixedFloat(buff);
  return defVal;
}
bool ConfigFile::readBool(const bool defVal) {
  char buff[6];
  if(this->readString(buff, sizeof(buff))) {
    switch(buff[0]) {
      case 't':
      case 'T':
      case '1':
        return true;
      default: 
        return false;    
    }
  }
  return defVal;
}
// Un champ ajouté après coup en fin d'enregistrement est absent des fichiers écrits avant lui : le
// lire quand même décalerait toute la suite. Les readXxx() consomment déjà leur séparateur, il
// suffit donc de relire l'octet qui vient d'être avalé -- si c'est le terminateur, l'enregistrement
// s'arrête là et les champs suivants gardent leur défaut.
bool ConfigFile::atRecordEnd() {
  uint32_t pos = this->file.position();
  if(pos == 0) return true;
  uint8_t term = CFG_REC_END;
  this->file.seek(pos - 1);
  if(this->file.read(&term, 1) != 1) term = CFG_REC_END;
  this->file.seek(pos);
  return term == CFG_REC_END;
}
// Émetteur unique du garde anti-recul des codes tournants (cf. ConfigFile.h) : reculer un code en
// restaurant une sauvegarde ancienne rendrait le moteur sourd jusqu'à rattrapage manuel.
uint16_t ShadeConfigFile::reconcileRollingCode(Preferences &pref, const char *prefId, uint16_t fromFile) {
  uint16_t rc = pref.getUShort(prefId, 0);
  uint16_t resolved = max(rc, fromFile);
  if(rc < resolved) pref.putUShort(prefId, resolved);
  return resolved;
}
bool ShadeConfigFile::begin(bool readOnly) { return this->begin("/shades.cfg", readOnly); }
bool ShadeConfigFile::begin(const char *filename, bool readOnly) { return ConfigFile::begin(filename, readOnly); }
bool ShadeConfigFile::end() { return ConfigFile::end(); }
bool ShadeConfigFile::save(SomfyShadeController *s) {
  this->header.version = SHADE_HDR_VER;
  this->header.roomRecordSize = ROOM_REC_SIZE;
  this->header.roomRecords = s->roomCount();
  this->header.shadeRecordSize = SHADE_REC_SIZE;
  this->header.length = SHADE_HDR_SIZE;
  this->header.shadeRecords = s->shadeCount();
  this->header.groupRecordSize = GROUP_REC_SIZE;
  this->header.groupRecords = s->groupCount();
  this->header.repeaterRecords = 1;
  this->header.repeaterRecordSize = REPEATER_REC_SIZE;
  this->header.settingsRecordSize = 0;
  this->header.netRecordSize = 0;
  this->header.transRecordSize = 0;
  this->writeHeader();
  for(uint8_t i = 0; i < SOMFY_MAX_ROOMS; i++) {
    SomfyRoom *room = &s->rooms[i];
    if(room->roomId != 0)
      this->writeRoomRecord(room);
  }
  for(uint8_t i = 0; i < SOMFY_MAX_SHADES; i++) {
    SomfyShade *shade = &s->shades[i];
    if(shade->getShadeId() != 255)
      this->writeShadeRecord(shade);
  }
  for(uint8_t i = 0; i < SOMFY_MAX_GROUPS; i++) {
    SomfyGroup *group = &s->groups[i];
    if(group->getGroupId() != 255)
      this->writeGroupRecord(group);
  }
  this->writeRepeaterRecord(s);
  this->writeListenerBlock(s);
  this->writeRepeaterNameBlock(s);
  this->writeRemoteNameBlock(s);
  return true;
}
// La sauvegarde s'écrit désormais en NDJSON (ConfigFileNdjson.cpp) ; save() -- shades.cfg -- ne
// bouge pas, et les lecteurs positionnels restent pour restaurer les générations 25 à 27.
bool ShadeConfigFile::backup(SomfyShadeController *s) {
  return this->backupNdjson(s);
}
bool ShadeConfigFile::validate() {
  if(!this->readHeader()) return false;
  if(this->header.version < 1) {
    TRACEF("Invalid Header Version:%u\n", (unsigned)this->header.version);
    return false;
  }
  if(this->header.shadeRecordSize < 100) {
    TRACEF("Invalid Shade Record Size:%u\n", (unsigned)this->header.shadeRecordSize);
    return false;
  }
  // Ces compteurs sont lus tels quels depuis le fichier (uint8_t, donc jusqu'à 255) puis utilisés
  // comme borne de boucle pour écrire directement dans s->rooms/shades/groups/repeaters, des
  // tableaux de taille fixe. Sans ce contrôle, un fichier de restauration forgé avec un nombre
  // d'enregistrements supérieur à la capacité réelle provoque une écriture hors limites.
  if(this->header.roomRecords > SOMFY_MAX_ROOMS) {
    TRACEF("Invalid Room Record Count:%u\n", (unsigned)this->header.roomRecords);
    return false;
  }
  if(this->header.shadeRecords > SOMFY_MAX_SHADES) {
    TRACEF("Invalid Shade Record Count:%u\n", (unsigned)this->header.shadeRecords);
    return false;
  }
  if(this->header.repeaterRecords > SOMFY_MAX_REPEATERS) {
    TRACEF("Invalid Repeater Record Count:%u\n", (unsigned)this->header.repeaterRecords);
    return false;
  }
  if(this->header.version > 10) {
    if(this->header.groupRecordSize < 100) {
      TRACEF("Invalid Group Record Size:%u\n", (unsigned)this->header.groupRecordSize);
      return false;
    }
    if(this->header.groupRecords > SOMFY_MAX_GROUPS) {
      TRACEF("Invalid Group Record Count:%u\n", (unsigned)this->header.groupRecords);
      return false;
    }
  }
  if(this->file.position() != this->header.length) {
    TRACEF("File not positioned at %u end of header: %d\n", this->header.length, this->file.position());
    return false;
  }
  
  // We should know the file size based upon the record information in the header
  uint32_t fsize = this->header.length + (this->header.shadeRecordSize * this->header.shadeRecords);
  if(this->header.version > 10) fsize += (this->header.groupRecordSize * this->header.groupRecords);
  if(this->header.version >= 19) fsize += (this->header.roomRecordSize * this->header.roomRecords);
  if(this->header.version > 13) {
    fsize += (this->header.settingsRecordSize);
    fsize += (this->header.netRecordSize);
    fsize += (this->header.transRecordSize);
  }
  if(this->header.version >= 21) {
    fsize += (this->header.repeaterRecordSize * this->header.repeaterRecords);
  }
  if(this->file.size() < fsize) {
    TRACEF("File size is not correct should be %d and got %d\n", fsize, this->file.size());
  }
  // Next check to see if the records match the header length.
  uint8_t recs = 0;
  uint32_t startPos = this->file.position();
  if(this->header.version >= 19) {
    while(recs < this->header.roomRecords) {
      uint32_t pos = this->file.position();
      if(!this->seekChar(CFG_REC_END)) {
        TRACEF("Failed to find the room record end %d\n", recs);
        return false;
      }
      if(this->file.position() - pos != this->header.roomRecordSize) {
        TRACEF("Room record length is %d and should be %d\n", this->file.position() - pos, this->header.roomRecordSize);
        return false;
      }
      recs++;
    }
    recs = 0;
  }
  while(recs < this->header.shadeRecords) {
    uint32_t pos = this->file.position();
    if(!this->seekChar(CFG_REC_END)) {
      TRACEF("Failed to find the shade record end %d\n", recs);
      return false;
    }
    if(this->file.position() - pos != this->header.shadeRecordSize) {
      TRACEF("Shade record length is %d and should be %d\n", this->file.position() - pos, this->header.shadeRecordSize);
      return false;
    }
    recs++;
  }
  if(this->header.version > 10) {
    recs = 0;
    while(recs < this->header.groupRecords) {
      uint32_t pos = this->file.position();
      if(!this->seekChar(CFG_REC_END)) {
        TRACEF("Failed to find the group record end %d\n", recs);
        return false;
      }
      recs++;
      if(this->file.position() - pos != this->header.groupRecordSize) {
        TRACEF("Group record length is %d and should be %d\n", this->file.position() - pos, this->header.groupRecordSize);
        return false;
      }
    }
  }
  if(this->header.version >= 21) {
    recs = 0;
    while(recs < this->header.repeaterRecords) {
      //uint32_t pos = this->file.position();
      if(!this->seekChar(CFG_REC_END)) {
        TRACEF("Failed to find the repeater record end %d\n", recs);
      }
      recs++;
      
    }
  }
  this->file.seek(startPos, SeekSet);
  return true;  
}
bool ShadeConfigFile::load(SomfyShadeController *s, const char *filename) {
  ShadeConfigFile file;
  bool success = file.begin(filename, true) && file.loadFile(s, filename);
  file.end();
  if(success && s->fixRemoteAddresses()) s->isDirty = true;
  if(success || strcmp(filename, "/shades.cfg") != 0) return success;
  // Fichier absent ou refusé : l'exemplaire précédent (cf. ConfigFile::end) le remplace, et
  // isDirty fait réécrire un shades.cfg sain au tour suivant.
  Serial.println("[CFG] shades.cfg unreadable, falling back to shades.cfg.bak");
  ShadeConfigFile bak;
  success = bak.begin("/shades.cfg.bak", true) && bak.loadFile(s, "/shades.cfg.bak");
  bak.end();
  if(success) {
    s->fixRemoteAddresses();
    s->isDirty = true;
  }
  return success;
}
bool ShadeConfigFile::restore(SomfyShadeController *s, const char *filename, restore_options_t &opts) {
  ShadeConfigFile file;
  if(file.begin(filename, true)) {
    // Le premier octet discrimine les deux contenus sans ambiguïté : `{` = NDJSON (fmt 1), un
    // chiffre = positionnel hérité (générations 25 à 27).
    bool success = file.file.peek() == '{' ? file.restoreNdjson(s, opts)
                                           : file.restoreFile(s, filename, opts);
    file.end();
    if(success) s->fixRemoteAddresses();
    return success;
  }
  return false;
}
bool ShadeConfigFile::restoreFile(SomfyShadeController *s, const char *filename, restore_options_t &opts) {
  bool opened = false;
  if(!this->isOpen()) {
    DBG_PRINTLN("Opening shade restore file");
    this->begin(filename, true);
    opened = true;
  }
  if(!this->validate()) {
    Serial.println("Shade restore file invalid!");
    if(opened) this->end();
    return false;
  }
  if(opts.shades) {
    DBG_PRINTLN("Restoring Rooms...");
    for(uint8_t i = 0; i < this->header.roomRecords; i++) {
      this->readRoomRecord(&s->rooms[i]);
      if(i > 0) DBG_PRINT(",");
      DBG_PRINT(s->rooms[i].roomId);
    }
    if(this->header.roomRecords < SOMFY_MAX_ROOMS) {
      uint8_t ndx = this->header.roomRecords;
      while(ndx < SOMFY_MAX_ROOMS) {
        ((SomfyRoom *)&s->rooms[ndx++])->clear();
      }
    }
    DBG_PRINTLN("Restoring Shades...");
    // We should be valid so start reading.
    for(uint8_t i = 0; i < this->header.shadeRecords; i++) {
      this->readShadeRecord(&s->shades[i]);
      if(i > 0) DBG_PRINT(",");
      DBG_PRINT(s->shades[i].getShadeId());
    }
    DBG_PRINTLN("");
    if(this->header.shadeRecords < SOMFY_MAX_SHADES) {
      uint8_t ndx = this->header.shadeRecords;
      // Clear out any positions that are not in the shade file.
      while(ndx < SOMFY_MAX_SHADES) {
        ((SomfyShade *)&s->shades[ndx++])->clear();
      }
    }
    DBG_PRINTLN("Restoring Groups...");
    for(uint8_t i = 0; i < this->header.groupRecords; i++) {
      if(i > 0) DBG_PRINT(",");
      DBG_PRINT(s->groups[i].getGroupId());
      this->readGroupRecord(&s->groups[i]);
    }
    DBG_PRINTLN("");
    if(this->header.groupRecords < SOMFY_MAX_GROUPS) {
      uint8_t ndx = this->header.groupRecords;
      // Clear out any positions that are not in the shade file.
      while(ndx < SOMFY_MAX_GROUPS) {
        ((SomfyGroup *)&s->groups[ndx++])->clear();
      }
    }
  }
  else {
    DBG_PRINTLN("Shade data ignored");
    // FF past the shades and groups.
    // Les PIÈCES sont écrites en premier dans le fichier (cf. save() et l'ordre de lecture de
    // validate()) : les oublier ici décalait tout ce qui suit -- répéteurs, réglages, réseau et
    // configuration radio étaient alors relus à la mauvaise position et écrasés par des valeurs
    // aberrantes, dès qu'on restaurait une sauvegarde en décochant "Équipements".
    uint32_t skip = (uint32_t)this->header.shadeRecords * this->header.shadeRecordSize
                  + (uint32_t)this->header.groupRecords * this->header.groupRecordSize;
    if(this->header.version >= 19) skip += (uint32_t)this->header.roomRecords * this->header.roomRecordSize;
    this->file.seek(this->file.position() + skip, SeekSet);
  }
  if(opts.repeaters) {
    DBG_PRINTLN("Restoring Repeaters...");
    if(this->header.repeaterRecords > 0) {
      memset(s->repeaters, 0x00, sizeof(uint32_t) * SOMFY_MAX_REPEATERS);
      for(uint8_t i = 0; i < this->header.repeaterRecords; i++) {
        this->readRepeaterRecord(s);
      }
    }
  }
  else {
    this->skipRecord("repeteurs", this->header.repeaterRecordSize);
  }
  if(opts.settings) {
    // First read out the data.
    this->readSettingsRecord();
  }
  else {
    this->skipRecord("reglages", this->header.settingsRecordSize);
  }
  if(opts.network || opts.mqtt) {
    this->readNetRecord(opts);
  }
  else {
    this->skipRecord("reseau", this->header.netRecordSize);
  }
  if(opts.shades) s->commit();
  if(opts.transceiver)
  {
    this->readTransRecord(s->transceiver.config);
    s->transceiver.save();
  }
  else {
    this->skipRecord("radio", this->header.transRecordSize);
  }
  // Le bloc des télécommandes écoutées vient APRÈS celui des plannings : quand ces derniers ne sont
  // pas restaurés, il faut quand même les enjamber pour l'atteindre.
  if(opts.shades) this->readScheduleBlock();
  else this->skipScheduleBlock();
  if(opts.listeners) this->readListenerBlock(s, true);
  else this->skipListenerBlock();
  // Absent d'une sauvegarde plus ancienne : linkRepeater() a déjà vidé les noms des répéteurs relus.
  if(opts.repeaters) this->readRepeaterNameBlock(s);
  if(opts.settings || opts.network) settings.save();
  if(opts.settings) settings.NTP.save();
  if(opts.network) {
    settings.IP.save();
    settings.WIFI.save();
    settings.Ethernet.save();
  }
  if(opts.mqtt) settings.MQTT.save();
  return true;
}
bool ShadeConfigFile::skipRecord(const char *what, uint16_t declaredSize) {
  if(declaredSize == 0) return true;
  uint32_t startPos = this->file.position();
  if(!this->seekChar(CFG_REC_END)) return false;
  uint32_t actual = this->file.position() - startPos;
  if(actual != declaredSize)
    Serial.printf("[CFG] record %s: %u bytes declared, %u actually read -- resynced\n",
      what, (unsigned)declaredSize, (unsigned)actual);
  return true;
}
bool ShadeConfigFile::readNetRecord(restore_options_t &opts) {
  if(this->header.netRecordSize > 0) {
    uint32_t startPos = this->file.position();
    if(opts.network) {
      DBG_PRINTLN("Reading network settings from file...");
      settings.connType = static_cast<conn_types_t>(this->readUInt8(static_cast<uint8_t>(conn_types_t::unset)));
      settings.IP.dhcp = this->readBool(true);
      char ip[24];
      this->readVarString(ip, sizeof(ip));
      settings.IP.ip.fromString(ip);
      this->readVarString(ip, sizeof(ip));
      settings.IP.gateway.fromString(ip);
      this->readVarString(ip, sizeof(ip));
      settings.IP.subnet.fromString(ip);
      this->readVarString(ip, sizeof(ip));
      settings.IP.dns1.fromString(ip);
      this->readVarString(ip, sizeof(ip));
      settings.IP.dns2.fromString(ip);
    }
    else {
      this->skipValue(4); // connType
      this->skipValue(6); // dhcp flag
      this->skipValue(24); // ip
      this->skipValue(24); // gateway
      this->skipValue(24); // subnet
      this->skipValue(24); // dns1
      this->skipValue(24); // dns2
    }
    if(this->header.version >= 22) {
      if(opts.mqtt) {
        // Le protocole est une CONSTANTE (cf. ConfigSettings.h) : la valeur portée par
        // la sauvegarde est lue pour ne pas décaler la suite -- l'enregistrement est positionnel --
        // puis jetée. Une sauvegarde faite sur une version antérieure peut porter "mqtts://".
        //
        // Taille écrite en clair, et non plus `sizeof(settings.MQTT.protocol)` : ce champ est
        // désormais un `const char *`, dont le sizeof vaut 4. Le drainage de readVarString()
        // rattraperait un plafond trop court, mais autant ne pas tronquer pour rien.
        char discardedProtocol[16];
        this->readVarString(discardedProtocol, sizeof(discardedProtocol));
        this->readVarString(settings.MQTT.hostname, sizeof(settings.MQTT.hostname));
        settings.MQTT.port = this->readUInt16(1883);
        settings.MQTT.pubDisco = this->readBool(false);
        this->readVarString(settings.MQTT.rootTopic, sizeof(settings.MQTT.rootTopic));
        this->readVarString(settings.MQTT.discoTopic, sizeof(settings.MQTT.discoTopic));
      }
      else {
        this->skipValue(16); // protocol -- constante, cf. la branche ci-dessus
        this->skipValue(sizeof(settings.MQTT.hostname));
        this->skipValue(6); // Port
        this->skipValue(6); // pubDisco
        this->skipValue(sizeof(settings.MQTT.rootTopic));
        this->skipValue(sizeof(settings.MQTT.discoTopic));
      }
    }
    if(opts.network) {
      if(strncmp(settings.serverId, this->header.serverId, sizeof(settings.serverId)) == 0) {
        DBG_PRINTLN("Restoring Ethernet adapter settings");
        settings.Ethernet.boardType = this->readUInt8(1);
        settings.Ethernet.phyType = this->readUInt8(0);
        settings.Ethernet.CLKMode = this->readUInt8(0);
        settings.Ethernet.phyAddress = this->readInt8(1);
        settings.Ethernet.PWRPin = this->readInt8(1);
        settings.Ethernet.MDCPin = this->readInt8(16);
        settings.Ethernet.MDIOPin = this->readInt8(23);
      }
    }
    if(this->file.position() != startPos + this->header.netRecordSize) {
      DBG_PRINTLN("Reading to end of network record");
      this->seekChar(CFG_REC_END);
    }
  }
  return true;
}
bool ShadeConfigFile::readTransRecord(transceiver_config_t &cfg) {
  if(this->header.transRecordSize > 0) {
    uint32_t startPos = this->file.position();
    DBG_PRINTLN("Reading Transceiver settings from file...");
    cfg.enabled = this->readBool(false);
    cfg.proto = static_cast<radio_proto>(this->readUInt8(0));
    cfg.type = this->readUInt8(56);
    if(this->header.version < 25) {
      cfg.radioBoardType = 0;
    } else {
      cfg.radioBoardType = this->readUInt8(0);
    }
    cfg.SCKPin = this->readUInt8(cfg.SCKPin);
    cfg.CSNPin = this->readUInt8(cfg.CSNPin);
    cfg.MOSIPin = this->readUInt8(cfg.MOSIPin);
    cfg.MISOPin = this->readUInt8(cfg.MISOPin);
    cfg.TXPin = this->readUInt8(cfg.TXPin);
    cfg.RXPin = this->readUInt8(cfg.RXPin);
    cfg.frequency = this->readFloat(cfg.frequency);
    cfg.rxBandwidth = this->readFloat(cfg.rxBandwidth);
    // Déviation présente en 74 (v24) et 78 (v25, premiers v26) ; absente en 68 et à partir de 79.
    if(this->header.transRecordSize >= 74 && this->header.transRecordSize <= 78) this->readFloat(0);
    cfg.txPower = this->readInt8(cfg.txPower);
    if(this->header.transRecordSize >= 79) cfg.rxFrequency = this->readFloat(cfg.frequency);
    else cfg.rxFrequency = cfg.frequency;
    if(this->file.position() != startPos + this->header.transRecordSize) {
      DBG_PRINTLN("Reading to end of transceiver record");
      this->seekChar(CFG_REC_END);
    }
    
  }
  return true; 
}
bool ShadeConfigFile::readSettingsRecord() {
  if(this->header.settingsRecordSize > 0) {
    DBG_PRINTLN("Reading settings from file...");
    char ver[24];
    this->readVarString(ver, sizeof(ver));
    this->readVarString(settings.hostname, sizeof(settings.hostname));
    this->readVarString(settings.NTP.ntpServer, sizeof(settings.NTP.ntpServer));
    this->readVarString(settings.NTP.posixZone, sizeof(settings.NTP.posixZone));
    // Un fichier 25 de v2.5.1 à v2.6.1 porte déjà la couleur : on la reconnaît à son guillemet,
    // le booléen uPnP qui suit sinon n'en a jamais.
    if(this->header.version >= 26 ||
       (this->header.version == 25 && this->file.peek() == CFG_TOK_QUOTE)) {
      this->readVarString(settings.accentColor, sizeof(settings.accentColor));
    } else {
      strncpy(settings.accentColor, "#1a5fb4", sizeof(settings.accentColor));
    }
    settings.ssdpBroadcast = this->readBool(false);
    if(this->header.version >= 20) settings.checkForUpdate = this->readBool(true);
    if(this->header.version >= 25) {
      // shades.cfg garde 1 octet pour la langue (compat binaire) -- converti vers le code ISO
      // désormais canonique en mémoire (settings.language est une string depuis la Phase 0 i18n).
      langIndexToCode(this->readUInt8(0), settings.language, sizeof(settings.language));
    } else {
      strlcpy(settings.language, "en", sizeof(settings.language));
    }
    if(this->header.version >= 27) {
      settings.headerMobileDisplay = this->readUInt8(0);
      settings.reverseDashboardColumns = this->readBool(false);
      this->readVarString(settings.defaultMobileTab, sizeof(settings.defaultMobileTab));
      settings.showRadioActivity = this->readBool(false);
      if(!this->atRecordEnd()) settings.themeMode = this->readUInt8(0);
      if(!this->atRecordEnd()) settings.showMovementIndicator = this->readBool(true);
      // Témoin LED. Une sauvegarde antérieure à ces champs s'arrête avant : la configuration en
      // place est alors conservée telle quelle, plutôt que remise à « aucune LED ». Les valeurs lues
      // passent les mêmes bornes que /setgeneral ; la collision avec une broche radio ou un relais,
      // elle, est rattrapée au redémarrage qui suit la restauration (StatusLed::_resolve).
      if(!this->atRecordEnd()) {
        int8_t pin = this->readInt8(-1);
        settings.ledPin = (pin < -1 || pin > 48) ? -1 : pin;
      }
      if(!this->atRecordEnd()) settings.ledActiveLow = this->readBool(false);
      if(!this->atRecordEnd()) settings.ledAddressable = this->readBool(false);
      if(!this->atRecordEnd()) {
        uint8_t order = this->readUInt8(0);
        settings.ledColorOrder = (order > 1) ? 0 : order;
      }
      if(!this->atRecordEnd()) {
        char color[sizeof(settings.ledColorActivity)];
        this->readVarString(color, sizeof(color));
        bool hex = color[0] == '#' && strlen(color) == 7;
        for(uint8_t i = 1; hex && i <= 6; i++) hex = isxdigit((unsigned char)color[i]);
        if(hex) strlcpy(settings.ledColorActivity, color, sizeof(settings.ledColorActivity));
      }
      if(!this->atRecordEnd()) settings.ledRfBlink = this->readBool(false);
      // Ancien identifiant de pack d'icônes, fonction retirée : lu pour garder l'alignement.
      if(!this->atRecordEnd()) { char skip[33]; this->readVarString(skip, sizeof(skip)); }
      if(!this->atRecordEnd()) settings.dashCompact = this->readUInt8(0) & 0x03;
    }
    // Taille annoncée trop courte de v2.5.1 à v2.6.1 : ne drainer que si la fin de ligne n'est
    // pas déjà lue, sinon l'enregistrement réseau est avalé et la radio jamais relue.
    if(!this->atRecordEnd()) {
      DBG_PRINTLN("Reading to end of settings record");
      this->seekChar(CFG_REC_END);
    }
  }
  return true;
}
bool ShadeConfigFile::readGroupRecord(SomfyGroup *group) {
  Preferences pref;  // instance LOCALE -- cf. l'invariant en tete de ConfigSettings.h
  pref.begin("ShadeCodes");
  uint32_t startPos = this->file.position();
  group->setGroupId(this->readUInt8(255));
  group->groupType = static_cast<group_types>(this->readUInt8(0));
  group->setRemoteAddress(this->readUInt32(0));
  this->readString(group->name, sizeof(group->name));
  group->proto = toRadioProto(this->readUInt8(0));
  group->bitLength = this->readUInt8(56);
  if(this->header.version == 23) group->lastRollingCode = this->readUInt16(0);
  uint8_t lsd = 0;
  memset(group->linkedShades, 0x00, sizeof(group->linkedShades));
  for(uint8_t j = 0; j < SOMFY_MAX_GROUPED_SHADES; j++) {
    uint8_t shadeId = this->readUInt8(0);
    // Do this to eliminate gaps.
    if(shadeId > 0) group->linkedShades[lsd++] = shadeId;
  }
  if(this->header.version >= 12) group->repeats = max(this->readUInt8(1), (uint8_t)1);
  if(this->header.version >= 13) group->sortOrder = this->readUInt8(group->getGroupId() - 1);
  else group->sortOrder = group->getGroupId() - 1;
  
  if(group->getGroupId() == 255) group->clear();
  else group->compressLinkedShadeIds();
  if(this->header.version >= 18) group->flipCommands = this->readBool(false);
  if(this->header.version >= 19) group->roomId = this->readUInt8(0);
  if(this->header.version >= 24) group->lastRollingCode = this->readUInt16(0);
  // Lu ici, à la place exacte qu'occupe l'écriture : le bloc NVS qui suit ne touche pas au fichier.
  if(this->header.version >= 27) group->ledFeedback = this->readBool(false);
  // Absent d'un enregistrement plus ancien : vidé, sinon une restauration garderait le choix courant.
  if(this->header.version >= 27 && this->header.groupRecordSize >= 239) this->readString(group->remoteModel, sizeof(group->remoteModel));
  else group->remoteModel[0] = '\0';
  if(group->getRemoteAddress() != 0)
    group->lastRollingCode = reconcileRollingCode(pref, group->getRemotePrefId(), group->lastRollingCode);
  
  pref.end();
  if(this->file.position() != startPos + this->header.groupRecordSize) {
    DBG_PRINTLN("Reading to end of group record");
    this->seekChar(CFG_REC_END);
  }
  return true;
}
bool ShadeConfigFile::readRepeaterRecord(SomfyShadeController *s) {
  uint32_t startPos = this->file.position();
  
  for(uint8_t i = 0; i < SOMFY_MAX_REPEATERS; i++) {
    s->linkRepeater(this->readUInt32(0));  
  }
  if(this->file.position() != startPos + this->header.repeaterRecordSize) {
    DBG_PRINTLN("Reading to end of repeater record");
    this->seekChar(CFG_REC_END);
  }
  return true;
}
bool ShadeConfigFile::readRoomRecord(SomfyRoom *room) {
  uint32_t startPos = this->file.position();
  room->roomId = this->readUInt8(0);
  this->readString(room->name, sizeof(room->name));
  room->sortOrder = this->readUInt8(room->roomId - 1);
  if(this->file.position() != startPos + this->header.roomRecordSize) {
    DBG_PRINTLN("Reading to end of room record");
    this->seekChar(CFG_REC_END);
  }
  return true;
}

static void cfgFavDecode(SomfyShade *shade, const char *in) {
  if(strlen(in) < SOMFY_MAX_FAVS * 4) return;
  for(uint8_t i = 0; i < SOMFY_MAX_FAVS * 2; i++) {
    char hex[3] = { in[i * 2], in[i * 2 + 1], 0 };
    uint8_t v = static_cast<uint8_t>(strtoul(hex, nullptr, 16));
    (i < SOMFY_MAX_FAVS ? shade->favPos : shade->favTilt)[i % SOMFY_MAX_FAVS] = v > 100 ? 255 : v;
  }
}
bool ShadeConfigFile::readShadeRecord(SomfyShade *shade) {
  Preferences pref;  // instance LOCALE -- cf. l'invariant en tete de ConfigSettings.h
  pref.begin("ShadeCodes");
  uint32_t startPos = this->file.position();
  shade->setShadeId(this->readUInt8(255));
  shade->paired = this->readBool(false);
  shade->shadeType = toShadeType(this->readUInt8(0));
  shade->setRemoteAddress(this->readUInt32(0));
  this->readString(shade->name, sizeof(shade->name));
  if(this->header.version < 3)
    shade->tiltType = this->readBool(false) ? tilt_types::none : tilt_types::tiltmotor;
  else
    shade->tiltType = toTiltType(this->readUInt8(0));
  if(this->header.version > 6) shade->proto = toRadioProto(this->readUInt8(0));
  if(this->header.version > 1) shade->bitLength = this->readUInt8(56);
  shade->upTime = this->readUInt32(shade->upTime);
  shade->downTime = this->readUInt32(shade->downTime);
  // Slot legacy (< v26) : une seule durée de tilt. Sert de valeur de départ pour les deux sens
  // tant que les champs v26 (lus plus bas) ne l'ont pas remplacée.
  uint32_t legacyTiltTime = this->readUInt32(shade->tiltTimeDown);
  shade->tiltTimeUp = legacyTiltTime;
  shade->tiltTimeDown = legacyTiltTime;
  if(this->header.version > 5) shade->stepSize = this->readUInt16(100);
  // Un enregistrement plus court ne porte pas toutes les places : sans cette remise à zéro,
  // une restauration garderait celles de l'objet en mémoire.
  for(uint8_t j = 0; j < SOMFY_MAX_LINKED_REMOTES; j++) shade->linkedRemotes[j] = SomfyLinkedRemote();
  for(uint8_t j = 0; j < SOMFY_LEGACY_LINKED_REMOTES; j++) {
    shade->linkedRemotes[j].setRemoteAddress(this->readUInt32(0));
    if(this->header.version < 5 && j == 4) break; // Prior to version 5 we only supported 5 linked remotes.
  }
  shade->lastRollingCode = this->readUInt16(0);
  if(this->header.version > 7) shade->flags = this->readUInt8(0);
  if(shade->getRemoteAddress() != 0)
    shade->lastRollingCode = reconcileRollingCode(pref, shade->getRemotePrefId(), shade->lastRollingCode);
  if(this->header.version < 4)
    shade->myPos = static_cast<float>(this->readUInt8(255));
  else {
    shade->myPos = this->readFloat(-1);
    shade->myTiltPos = this->readFloat(-1);
  }
  if(shade->myPos > 100 || shade->myPos < 0) shade->myPos = -1;
  if(shade->myTiltPos > 100 || shade->myTiltPos < 0) shade->myTiltPos = -1;
  shade->currentPos = cfgClampPos(this->readFloat(0));
  shade->currentTiltPos = cfgClampPos(this->readFloat(0));
  if(shade->tiltType == tilt_types::none || shade->shadeType != shade_types::blind) {
    shade->myTiltPos = -1;
    shade->currentTiltPos = 0;
    shade->tiltType = tilt_types::none;
  }
  if(this->header.version < 3) {
    shade->currentPos = shade->currentPos * 100;
    shade->currentTiltPos = shade->currentTiltPos * 100;
  }
  shade->target = floor(shade->currentPos);
  shade->tiltTarget = floor(shade->currentTiltPos);
  if(this->header.version >= 9) shade->flipCommands = this->readBool(false);
  if(this->header.version >= 10) shade->flipPosition = this->readBool(false);
  if(this->header.version >= 12) shade->repeats = max(this->readUInt8(1), (uint8_t)1);
  if(this->header.version >= 13) shade->sortOrder = this->readUInt8(shade->getShadeId() - 1);
  else shade->sortOrder = shade->getShadeId() - 1;
  if(this->header.version > 14) {
    shade->gpioUp = this->readUInt8(shade->gpioUp);
    shade->gpioDown = this->readUInt8(shade->gpioDown);
  }
  if(this->header.version > 15)
    shade->gpioMy = this->readUInt8(shade->gpioMy);
  if(this->header.version > 16)
    shade->gpioFlags = this->readUInt8(shade->gpioFlags);
  if(shade->getShadeId() == 255) shade->clear();
  else if(shade->tiltType == tilt_types::tiltonly) {
    shade->myPos = shade->currentPos = shade->target = 100.0f;
  }
  pref.end();
  shade->applyGpioModes();
  if(this->header.version >= 19) shade->roomId = this->readUInt8(0);
  if(this->header.version >= 27) {
    shade->ledFeedback = this->readBool(false);
    // Calibration séparée montée/descente : écrase la valeur unique lue plus haut.
    shade->tiltTimeUp = this->readUInt32(shade->tiltTimeUp);
    shade->tiltTimeDown = this->readUInt32(shade->tiltTimeDown);
    shade->tiltFirstOnOpen = this->readBool(shade->tiltFirstOnOpen);
    shade->tiltFirstOnClose = this->readBool(shade->tiltFirstOnClose);
    shade->slackUp = this->readUInt32(shade->slackUp);
    shade->slackDown = this->readUInt32(shade->slackDown);
    shade->outputMode = static_cast<switch_output_t>(this->readUInt8(static_cast<uint8_t>(switch_output_t::latching)));
    shade->pulseTime = this->readUInt16(shade->pulseTime);
    shade->stateVocab = static_cast<switch_vocab_t>(this->readUInt8(static_cast<uint8_t>(switch_vocab_t::onOff)));
    // Gardé par la taille et non par la version : un enregistrement de 352 octets s'arrête à
    // stateVocab, lire un champ de plus mordrait sur l'enregistrement suivant.
    if(this->header.shadeRecordSize >= 356) shade->setupSteps = this->readUInt8(0);
    // Places 8..15, même garde par la taille. Boucle partant de 0 et à accolades : c'est la seule
    // forme que check_config_layout.py sait déplier.
    if(this->header.shadeRecordSize >= 444) {
      for(uint8_t j = 0; j < SOMFY_EXTRA_LINKED_REMOTES; j++) {
        shade->linkedRemotes[SOMFY_LEGACY_LINKED_REMOTES + j].setRemoteAddress(this->readUInt32(0));
      }
    }
    if(this->header.shadeRecordSize >= 477) this->readString(shade->remoteModel, sizeof(shade->remoteModel));
    else shade->remoteModel[0] = '\0';
    if(this->header.shadeRecordSize >= 499) {
      shade->upMidTime = this->readUInt32(0);
      shade->downMidTime = this->readUInt32(0);
    }
    else shade->upMidTime = shade->downMidTime = 0;
    if(this->header.shadeRecordSize >= 524) {
      char favs[25];
      this->readString(favs, 25);
      cfgFavDecode(shade, favs);
    }
  }
  else shade->remoteModel[0] = '\0';
  if(this->file.position() != startPos + this->header.shadeRecordSize) {
    DBG_PRINTLN("Reading to end of shade record");
    this->seekChar(CFG_REC_END);
  }
  return true;
}
bool ShadeConfigFile::loadFile(SomfyShadeController *s, const char *filename) {
  bool opened = false;
  if(!this->isOpen()) {
    DBG_PRINTLN("Opening shade config file");
    this->begin(filename, true);
    opened = true;
  }
  if(!this->validate()) {
    Serial.println("Shade config file invalid!");
    if(opened) this->end();
    return false;
  }
  for(uint8_t i = 0; i < this->header.roomRecords;i++) {
    this->readRoomRecord(&s->rooms[i]);
  }
  if(this->header.roomRecords < SOMFY_MAX_ROOMS) {
    uint8_t ndx = this->header.roomRecords;
    // Clear out any positions that are not in the shade file.
    while(ndx < SOMFY_MAX_ROOMS) {
      ((SomfyRoom *)&s->rooms[ndx++])->clear();
    }
  }
  
  // We should be valid so start reading.
  for(uint8_t i = 0; i < this->header.shadeRecords; i++) {
    this->readShadeRecord(&s->shades[i]);
  }
  if(this->header.shadeRecords < SOMFY_MAX_SHADES) {
    uint8_t ndx = this->header.shadeRecords;
    // Clear out any positions that are not in the shade file.
    while(ndx < SOMFY_MAX_SHADES) {
      ((SomfyShade *)&s->shades[ndx++])->clear();
    }
  }
  for(uint8_t i = 0; i < this->header.groupRecords; i++) {
    this->readGroupRecord(&s->groups[i]);
  }
  if(this->header.groupRecords < SOMFY_MAX_GROUPS) {
    uint8_t ndx = this->header.groupRecords;
    // Clear out any positions that are not in the shade file.
    while(ndx < SOMFY_MAX_GROUPS) {
      ((SomfyGroup *)&s->groups[ndx++])->clear();
    }
  }
  if(this->header.repeaterRecords > 0) {
    memset(s->repeaters, 0x00, sizeof(uint32_t) * SOMFY_MAX_REPEATERS);
    for(uint8_t i = 0; i < this->header.repeaterRecords; i++)
      this->readRepeaterRecord(s);
  }
  this->readListenerBlock(s, false);
  this->readRepeaterNameBlock(s);
  this->readRemoteNameBlock(s);
  if(opened) {
    DBG_PRINTLN("Closing shade config file");
    this->end();
  }
  return true;
}
bool ShadeConfigFile::writeGroupRecord(SomfyGroup *group) {
  this->writeUInt8(group->getGroupId());
  this->writeUInt8(static_cast<uint8_t>(group->groupType));
  this->writeUInt32(group->getRemoteAddress());
  this->writeString(group->name, sizeof(group->name));
  this->writeUInt8(static_cast<uint8_t>(group->proto));
  this->writeUInt8(group->bitLength);
  for(uint8_t j = 0; j < SOMFY_MAX_GROUPED_SHADES; j++) {
    this->writeUInt8(group->linkedShades[j]);
  }
  this->writeUInt8(group->repeats);
  this->writeUInt8(group->sortOrder);
  this->writeBool(group->flipCommands);
  this->writeUInt8(group->roomId);
  this->writeUInt16(group->lastRollingCode);
  this->writeBool(group->ledFeedback);
  this->writeString(group->remoteModel, sizeof(group->remoteModel), CFG_REC_END);
  return true;
}
bool ShadeConfigFile::writeRepeaterRecord(SomfyShadeController *s) {
  for(uint8_t i = 0; i < SOMFY_MAX_REPEATERS; i++) {
    this->writeUInt32(s->repeaters[i], i == SOMFY_MAX_REPEATERS - 1 ? CFG_REC_END : CFG_VALUE_SEP);
  }
  return true;
}
bool ShadeConfigFile::writeRoomRecord(SomfyRoom *room) {
  this->writeUInt8(room->roomId);
  this->writeString(room->name, sizeof(room->name));
  this->writeUInt8(room->sortOrder, CFG_REC_END);
  return true;
}
static void cfgFavEncode(const SomfyShade *shade, char *out) {
  for(uint8_t i = 0; i < SOMFY_MAX_FAVS * 2; i++)
    snprintf(out + i * 2, 3, "%02X", i < SOMFY_MAX_FAVS ? shade->favPos[i] : shade->favTilt[i - SOMFY_MAX_FAVS]);
}
bool ShadeConfigFile::writeShadeRecord(SomfyShade *shade) {
  if(shade->tiltType == tilt_types::none || shade->shadeType != shade_types::blind) {
    shade->myTiltPos = -1;
    shade->currentTiltPos = 0;
    shade->tiltType = tilt_types::none;
  }
  this->writeUInt8(shade->getShadeId());
  this->writeBool(shade->paired);
  this->writeUInt8(static_cast<uint8_t>(shade->shadeType));
  this->writeUInt32(shade->getRemoteAddress());
  this->writeString(shade->name, sizeof(shade->name));
  this->writeUInt8(static_cast<uint8_t>(shade->tiltType));
  this->writeUInt8(static_cast<uint8_t>(shade->proto));
  this->writeUInt8(shade->bitLength);
  this->writeUInt32(shade->upTime);
  this->writeUInt32(shade->downTime);
  this->writeUInt32(shade->tiltTimeDown);
  this->writeUInt16(shade->stepSize);
  for(uint8_t j = 0; j < SOMFY_LEGACY_LINKED_REMOTES; j++) {
    this->writeUInt32(shade->linkedRemotes[j].getRemoteAddress());
  }
  this->writeUInt16(shade->lastRollingCode);
  if(shade->getShadeId() != 255) {
    this->writeUInt8(shade->flags & 0xFF);
    this->writeFloat(shade->myPos, 5);
    this->writeFloat(shade->myTiltPos, 5);
    this->writeFloat(shade->currentPos, 5);
    this->writeFloat(shade->currentTiltPos, 5);
  }
  else {
    // Make sure that we write cleared values when the shade is deleted.
    this->writeUInt8(0);
    this->writeFloat(-1.0f, 5); // MyPos
    this->writeFloat(-1.0f, 5); // MyTiltPos
    this->writeFloat(0.0f, 5);  // currentPos
    this->writeFloat(0.0f, 5); // currentTiltPos
  }
  this->writeBool(shade->flipCommands);
  this->writeBool(shade->flipPosition);
  this->writeUInt8(shade->repeats);
  this->writeUInt8(shade->sortOrder);
  this->writeUInt8(shade->gpioUp);
  this->writeUInt8(shade->gpioDown);
  this->writeUInt8(shade->gpioMy);
  this->writeUInt8(shade->gpioFlags);
  this->writeUInt8(shade->roomId);
  this->writeBool(shade->ledFeedback);
  this->writeUInt32(shade->tiltTimeUp);
  this->writeUInt32(shade->tiltTimeDown);
  this->writeBool(shade->tiltFirstOnOpen);
  this->writeBool(shade->tiltFirstOnClose);
  this->writeUInt32(shade->slackUp);
  this->writeUInt32(shade->slackDown);
  // Mode de sortie et vocabulaire d'état des interrupteurs. Rejoignent le bloc 27 existant plutôt
  // que de créer un palier : rien n'a jamais été distribué en 27 (26 est la v2.6.2) -- il n'y a
  // donc aucune frontière de compat entre les champs de ce bloc. Le token de fin migre sur le dernier champ écrit.
  this->writeUInt8(static_cast<uint8_t>(shade->outputMode));
  this->writeUInt16(shade->pulseTime);
  this->writeUInt8(static_cast<uint8_t>(shade->stateVocab));
  this->writeUInt8(shade->setupSteps);
  for(uint8_t j = 0; j < SOMFY_EXTRA_LINKED_REMOTES; j++) {
    this->writeUInt32(shade->linkedRemotes[SOMFY_LEGACY_LINKED_REMOTES + j].getRemoteAddress());
  }
  this->writeString(shade->remoteModel, sizeof(shade->remoteModel));
  this->writeUInt32(shade->upMidTime);
  this->writeUInt32(shade->downMidTime);
  char favs[25];
  cfgFavEncode(shade, favs);
  this->writeString(favs, 25, CFG_REC_END);
  return true;
}
bool ShadeConfigFile::exists() {
  fs::FS &fs = CfgStore::fsFor("/shades.cfg");
  return fs.exists("/shades.cfg") || fs.exists("/shades.cfg.bak");
}



bool ScheduleConfigFile::begin(bool readOnly) { return this->begin("/schedules.cfg", readOnly); }
bool ScheduleConfigFile::begin(const char *filename, bool readOnly) { return ConfigFile::begin(filename, readOnly); }
bool ScheduleConfigFile::end() { return ConfigFile::end(); }
bool ScheduleConfigFile::exists() {
  fs::FS &fs = CfgStore::fsFor("/schedules.cfg");
  return fs.exists("/schedules.cfg") || fs.exists("/schedules.cfg.bak");
}

bool ConfigFile::writeScheduleRecord(ScheduleRule *rule) {
  this->writeUInt8(rule->getId());
  this->writeString(rule->name, sizeof(rule->name));
  this->writeUInt8(rule->dayMask);
  this->writeUInt8(rule->hour);
  this->writeUInt8(rule->minute);
  this->writeUInt8(static_cast<uint8_t>(rule->targetType));
  this->writeUInt8(rule->targetId);
  this->writeUInt8(rule->targetPos);
  this->writeInt8(rule->targetTilt);
  this->writeBool(rule->enabled);
  this->writeUInt8(rule->retries);
  this->writeUInt8(static_cast<uint8_t>(rule->positionMode));
  this->writeUInt8(static_cast<uint8_t>(rule->timeRef));
  this->writeInt16(rule->sunOffset, CFG_REC_END);
  return true;
}
bool ConfigFile::readScheduleRecord(ScheduleRule *rule) {
  uint32_t startPos = this->file.position();
  rule->setId(this->readUInt8(255));
  this->readString(rule->name, sizeof(rule->name));
  rule->dayMask = this->readUInt8(0);
  rule->hour = this->readUInt8(0);
  rule->minute = this->readUInt8(0);
  rule->targetType = static_cast<schedule_target_t>(this->readUInt8(0));
  rule->targetId = this->readUInt8(255);
  rule->targetPos = this->readUInt8(0);
  rule->targetTilt = this->readInt8(-1);
  rule->enabled = this->readBool(true);
  rule->retries = this->readUInt8(0);
  rule->positionMode = static_cast<schedule_position_mode_t>(this->readUInt8(0));
  rule->timeRef = static_cast<schedule_time_ref_t>(this->readUInt8(0));
  rule->sunOffset = this->readInt16(0);
  rule->sanitize();
  if(this->file.position() != startPos + SCHEDULE_REC_SIZE) {
    DBG_PRINTLN("Reading to end of schedule record");
    this->seekChar(CFG_REC_END);
  }
  return true;
}
bool ScheduleConfigFile::save(ScheduleController *s) {
  this->writeUInt8(SCHEDULE_HDR_VER);
  this->writeUInt16(SCHEDULE_REC_SIZE);
  this->writeUInt8(s->scheduleCount(), CFG_REC_END);
  for(uint8_t i = 0; i < SOMFY_MAX_SCHEDULES; i++) {
    ScheduleRule *rule = &s->schedules[i];
    if(rule->getId() != 255) this->writeScheduleRecord(rule);
  }
  return true;
}
bool ScheduleConfigFile::loadFile(ScheduleController *s, const char *filename) {
  if(!this->begin(filename, true)) return false;
  uint8_t version = this->readUInt8(0);
  uint16_t recSize = this->readUInt16(0);
  uint8_t recCount = this->readUInt8(0);
  // 60 = taille du premier format (dayMask..enabled) : en dessous, l'en-tête n'est pas le nôtre.
  if(version < 1 || recSize < 60) { this->end(); return false; }
  for(uint8_t i = 0; i < recCount && i < SOMFY_MAX_SCHEDULES; i++) {
    this->readScheduleRecord(&s->schedules[i]);
  }
  this->end();
  return true;
}
bool ScheduleConfigFile::load(ScheduleController *s, const char *filename) {
  ScheduleConfigFile file;
  if(file.loadFile(s, filename) || strcmp(filename, "/schedules.cfg") != 0) return true;
  Serial.println("[CFG] schedules.cfg unreadable, falling back to schedules.cfg.bak");
  ScheduleConfigFile bak;
  bool success = bak.loadFile(s, "/schedules.cfg.bak");
  if(success) s->isDirty = true;
  return success;
}

bool ShadeConfigFile::readScheduleBlock() {
  uint32_t pos = this->file.position();
  uint32_t size = this->file.size();
  bool present = false;
  uint8_t count = 0;
  if(size >= pos + 14) {
    uint8_t version = this->readUInt8(0);
    uint16_t recSize = this->readUInt16(0);
    uint8_t recCount = this->readUInt8(255);
    if(version > 0 && version <= SCHEDULE_HDR_VER && recSize > 0 && recSize <= 255 && recCount <= SOMFY_MAX_SCHEDULES) {
      present = true;
      count = recCount;
    }
    else {
      Serial.printf("[CFG] schedules block unreadable (version %u, size %u, count %u) -- skipped\n",
        (unsigned)version, (unsigned)recSize, (unsigned)recCount);
      this->file.seek(pos, SeekSet);
    }
  }
  schedule.lock();
  for(uint8_t i = 0; i < SOMFY_MAX_SCHEDULES; i++) schedule.schedules[i].clear();
  if(present) {
    for(uint8_t i = 0; i < count; i++) this->readScheduleRecord(&schedule.schedules[i]);
  }
  else {
    Serial.println("[CFG] backup has no schedules block -- device schedules cleared");
  }
  schedule.isDirty = true;
  schedule.unlock();
  schedule.commit();
  DBG_PRINTF("Restored %u schedule(s)\n", (unsigned)count);
  return true;
}
// Même en-tête que le bloc plannings (version, taille, nombre : 14 octets) ; on enjambe ensuite
// la ligne de chaque planning par son délimiteur, pas par la taille annoncée.
bool ShadeConfigFile::skipScheduleBlock() {
  uint32_t pos = this->file.position();
  if(this->file.size() < pos + 14) return true;
  uint8_t version = this->readUInt8(0);
  uint16_t recSize = this->readUInt16(0);
  uint8_t recCount = this->readUInt8(255);
  if(version == 0 || version > SCHEDULE_HDR_VER || recSize == 0 || recSize > 255 || recCount > SOMFY_MAX_SCHEDULES) {
    this->file.seek(pos, SeekSet);
    return false;
  }
  for(uint8_t i = 0; i < recCount; i++) {
    if(!this->seekChar(CFG_REC_END)) return false;
  }
  return true;
}
// Bloc autonome ajouté EN FIN de fichier plutôt que deux champs de plus dans l'en-tête : la
// longueur d'en-tête (SHADE_HDR_SIZE) et le contrôle de position de validate() restent intacts,
// et un lecteur qui ne connaît pas le bloc s'arrête simplement avant lui. Dans shades.cfg il suit
// l'enregistrement des répéteurs ; dans un .backup, le bloc plannings.
bool ShadeConfigFile::writeListenerBlock(SomfyShadeController *s) {
  this->writeUInt8(LISTENER_HDR_VER);
  this->writeUInt16(LISTENER_REC_SIZE);
  this->writeUInt8(s->listenerCount(), CFG_REC_END);
  for(uint8_t i = 0; i < SOMFY_MAX_LISTENERS; i++) {
    somfy_listener_t *l = &s->listeners[i];
    if(l->address == 0) continue;
    this->writeUInt32(l->address);
    this->writeString(l->name, sizeof(l->name), CFG_REC_END);
  }
  return true;
}
// `restoring` à faux (chargement de shades.cfg) : le fichier fait foi, un bloc absent donne une
// liste vide. À vrai (restauration) : une sauvegarde antérieure à la fonction n'a pas de bloc, et
// la liste de l'appareil est alors conservée plutôt qu'effacée sans raison.
bool ShadeConfigFile::readListenerBlock(SomfyShadeController *s, bool restoring) {
  uint32_t pos = this->file.position();
  bool present = false;
  uint8_t count = 0;
  uint16_t recSize = 0;
  if(this->header.version >= 27 && this->file.size() >= pos + 14) {
    uint8_t version = this->readUInt8(0);
    recSize = this->readUInt16(0);
    uint8_t recCount = this->readUInt8(255);
    if(version > 0 && version <= LISTENER_HDR_VER && recSize > 0 && recSize <= 255 && recCount <= SOMFY_MAX_LISTENERS) {
      present = true;
      count = recCount;
    }
    else {
      Serial.printf("[CFG] listened-remotes block unreadable (version %u, size %u, count %u) -- skipped\n",
        (unsigned)version, (unsigned)recSize, (unsigned)recCount);
      this->file.seek(pos, SeekSet);
    }
  }
  if(!present && restoring) {
    Serial.println("[CFG] backup has no listened-remotes block -- device list kept");
    return true;
  }
  // linkListener() ci-dessous marque la config à réécrire : inutile au simple chargement, où l'on
  // relit justement ce qui est sur la Flash.
  bool wasDirty = s->isDirty;
  for(uint8_t i = 0; i < SOMFY_MAX_LISTENERS; i++) s->listeners[i] = somfy_listener_t();
  for(uint8_t i = 0; i < count; i++) {
    uint32_t startPos = this->file.position();
    uint32_t address = this->readUInt32(0);
    char name[sizeof(somfy_listener_t::name)];
    this->readString(name, sizeof(name));
    if(this->file.position() != startPos + recSize) this->seekChar(CFG_REC_END);
    // Passe par linkListener() pour que les refus (doublon, répéteur, adresse propre d'un
    // équipement) s'appliquent aussi à un fichier forgé ou à une sauvegarde d'un autre boîtier.
    if(address != 0) s->linkListener(address, name);
  }
  s->isDirty = restoring ? true : wasDirty;
  DBG_PRINTF("Loaded %u listener(s)\n", (unsigned)s->listenerCount());
  return true;
}
bool ShadeConfigFile::skipListenerBlock() {
  uint32_t pos = this->file.position();
  if(this->header.version < 27 || this->file.size() < pos + 14) return true;
  uint8_t version = this->readUInt8(0);
  uint16_t recSize = this->readUInt16(0);
  uint8_t recCount = this->readUInt8(255);
  if(version == 0 || version > LISTENER_HDR_VER || recSize == 0 || recSize > 255 || recCount > SOMFY_MAX_LISTENERS) {
    this->file.seek(pos, SeekSet);
    return false;
  }
  for(uint8_t i = 0; i < recCount; i++) {
    if(!this->seekChar(CFG_REC_END)) return false;
  }
  return true;
}
// Noms des répéteurs : bloc à part, après celui des télécommandes écoutées, plutôt qu'un champ
// de plus dans l'enregistrement des répéteurs (taille fixe, relu par les versions antérieures).
// Seuls les répéteurs nommés y figurent ; le nom est rattaché par l'adresse, pas par le rang.
bool ShadeConfigFile::writeRepeaterNameBlock(SomfyShadeController *s) {
  uint8_t count = 0;
  for(uint8_t i = 0; i < SOMFY_MAX_REPEATERS; i++)
    if(s->repeaters[i] != 0 && s->repeaterNames[i][0]) count++;
  this->writeUInt8(REPEATER_NAME_HDR_VER);
  this->writeUInt16(REPEATER_NAME_REC_SIZE);
  this->writeUInt8(count, CFG_REC_END);
  for(uint8_t i = 0; i < SOMFY_MAX_REPEATERS; i++) {
    if(s->repeaters[i] == 0 || !s->repeaterNames[i][0]) continue;
    this->writeUInt32(s->repeaters[i]);
    this->writeString(s->repeaterNames[i], sizeof(s->repeaterNames[i]), CFG_REC_END);
  }
  return true;
}
// Noms des télécommandes liées : dernier bloc, même forme que celui des répéteurs. Un firmware
// antérieur s'arrête avant et ne le lit pas. Pas relu par restoreFile() : les sauvegardes
// positionnelles (générations 25 à 27) n'en ont pas, et un bloc précédent sauté le décalerait.
bool ShadeConfigFile::writeRemoteNameBlock(SomfyShadeController *s) {
  uint8_t count = 0;
  for(uint8_t i = 0; i < SOMFY_MAX_REMOTE_NAMES; i++)
    if(s->remoteNames[i].address != 0 && s->remoteNames[i].name[0] && s->isLinkedRemote(s->remoteNames[i].address)) count++;
  this->writeUInt8(REMOTE_NAME_HDR_VER);
  this->writeUInt16(REMOTE_NAME_REC_SIZE);
  this->writeUInt8(count, CFG_REC_END);
  for(uint8_t i = 0; i < SOMFY_MAX_REMOTE_NAMES; i++) {
    somfy_remote_name_t *r = &s->remoteNames[i];
    if(r->address == 0 || !r->name[0] || !s->isLinkedRemote(r->address)) continue;
    this->writeUInt32(r->address);
    this->writeString(r->name, sizeof(r->name), CFG_REC_END);
  }
  return true;
}
bool ShadeConfigFile::readRemoteNameBlock(SomfyShadeController *s) {
  for(uint8_t i = 0; i < SOMFY_MAX_REMOTE_NAMES; i++) s->remoteNames[i] = somfy_remote_name_t();
  uint32_t pos = this->file.position();
  if(this->header.version < 27 || this->file.size() < pos + 14) return true;
  uint8_t version = this->readUInt8(0);
  uint16_t recSize = this->readUInt16(0);
  uint8_t recCount = this->readUInt8(255);
  if(version == 0 || version > REMOTE_NAME_HDR_VER || recSize == 0 || recSize > 255 || recCount > SOMFY_MAX_REMOTE_NAMES) {
    Serial.printf("[CFG] remote names block unreadable (version %u, size %u, count %u) -- skipped\n",
      (unsigned)version, (unsigned)recSize, (unsigned)recCount);
    this->file.seek(pos, SeekSet);
    return false;
  }
  bool wasDirty = s->isDirty;
  for(uint8_t i = 0; i < recCount; i++) {
    uint32_t startPos = this->file.position();
    uint32_t address = this->readUInt32(0);
    char name[sizeof(s->remoteNames[0].name)];
    this->readString(name, sizeof(name));
    if(this->file.position() != startPos + recSize) this->seekChar(CFG_REC_END);
    s->renameRemote(address, name);
  }
  s->isDirty = wasDirty;
  return true;
}
bool ShadeConfigFile::readRepeaterNameBlock(SomfyShadeController *s) {
  uint32_t pos = this->file.position();
  if(this->header.version < 27 || this->file.size() < pos + 14) return true;
  uint8_t version = this->readUInt8(0);
  uint16_t recSize = this->readUInt16(0);
  uint8_t recCount = this->readUInt8(255);
  if(version == 0 || version > REPEATER_NAME_HDR_VER || recSize == 0 || recSize > 255 || recCount > SOMFY_MAX_REPEATERS) {
    Serial.printf("[CFG] repeater names block unreadable (version %u, size %u, count %u) -- skipped\n",
      (unsigned)version, (unsigned)recSize, (unsigned)recCount);
    this->file.seek(pos, SeekSet);
    return false;
  }
  bool wasDirty = s->isDirty;
  for(uint8_t i = 0; i < recCount; i++) {
    uint32_t startPos = this->file.position();
    uint32_t address = this->readUInt32(0);
    char name[sizeof(s->repeaterNames[0])];
    this->readString(name, sizeof(name));
    if(this->file.position() != startPos + recSize) this->seekChar(CFG_REC_END);
    s->renameRepeater(address, name);
  }
  // Restauration : opts.repeaters a déjà marqué la config à réécrire ; au chargement, rien à écrire.
  s->isDirty = wasDirty;
  return true;
}
