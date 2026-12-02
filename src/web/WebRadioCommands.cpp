// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2023 Robert Strouse <https://github.com/rstrouse>
// SPDX-FileCopyrightText: 2026 xkain <https://github.com/xkain>
// Additional terms under AGPL-3.0 section 7(b): see LICENSE.ADDITIONAL-TERMS
#include "ConfigSettings.h"
#include "Utils.h"
#include "somfy/Somfy.h"
#include "StatusLed.h"
#include "WResp.h"
#include "Web.h"
#include "WebCommon.h"
#include "WebRadioCommands.h"
#include "somfy/RadioJobs.h"
#include "../JsonHelpers.h"

extern ConfigSettings settings;
extern SomfyShadeController somfy;
extern Web webServer;

namespace WebRadioCommands {

  void handleShadeCommand(AsyncWebServerRequest *request) {
    if (request->method() == AsyncHttp::OPTIONS) { request->send(200, "OK"); return; }
    if(!webServer.isAuthenticated(request, false)) return;
    WebRequestMethodComposite method = request->method();
    uint8_t shadeId = 255;
    uint8_t target = 255;
    uint8_t stepSize = 0;
    int8_t repeat = -1;
    somfy_commands command = somfy_commands::My;
    if (method == AsyncHttp::GET || method == AsyncHttp::PUT || method == AsyncHttp::POST) {
      if (request->hasArg("shadeId")) {
        shadeId = atoi(request->arg("shadeId").c_str());
        if (request->hasArg("command")) command = translateSomfyCommand(request->arg("command"));
        else if (request->hasArg("target")) target = atoi(request->arg("target").c_str());
        if (request->hasArg("repeat")) repeat = atoi(request->arg("repeat").c_str());
        if(request->hasArg("stepSize")) stepSize = atoi(request->arg("stepSize").c_str());
      }
      else if (asyncHasBody(request)) {
        DBG_PRINTLN("Sending Shade Command");
        if(settings.enableDebugLogs) { Serial.print("Received:"); Serial.println(asyncBodyPtr(request)); }
        DynamicJsonDocument doc(512);
        DeserializationError err = deserializeJson(doc, asyncBodyPtr(request), asyncBodyLen(request));
        if (err) {
          webServer.handleDeserializationError(request, err);
          return;
        }
        else {
          JsonObject obj = doc.as<JsonObject>();
          if(!jget(obj, "shadeId", shadeId))
           {
            webServer.sendError(request, 500, "No shade id was supplied.");
            return;   // Sans ce return, le flux reprenait apres le bloc et posait une SECONDE reponse
          }
          if (obj.containsKey("command")) {
              const char *scmd = obj["command"] | "";
              command = translateSomfyCommand(scmd);
          }
          else if (obj.containsKey("target")) {
              target = obj["target"].as<uint8_t>();
          }
          jget(obj, "repeat", repeat);
          jget(obj, "stepSize", stepSize);
        }
      }
      else {
        webServer.sendError(request, 500, "No shade object supplied.");
        return;   // Sans ce return, le flux reprenait apres le bloc et posait une SECONDE reponse
      }
      SomfyShade* shade = somfy.getShadeById(shadeId);
      if (shade) {
        // Send the command to the shade.
        bool queued = target <= 100
            ? radioJobs.shadeTarget(shadeId, shade->transformPosition(target))
            : radioJobs.shadeCommand(shadeId, command, repeat > 0 ? repeat : RADIO_REPEAT_DEFAULT, stepSize);
        if(!queued) {
          webServer.sendError(request, 503, "Radio queue full.");
          return;
        }
        JsonAsyncResponse resp;
        resp.beginResponse(request);
        resp.beginObject();
        // Route au niveau `false`, secrets au niveau CONFIG, comme /shades : en mode « config seule »
        // la réponse sortait l'adresse et le code tournant sans clé (idem les 8 routes qui suivent).
        shade->toJSONRef(resp, webServer.checkAuth(request, true));
        resp.endObject();
        resp.endResponse();
      }
      else {
          webServer.sendError(request, 500, "Shade with the specified id not found.");
      }
    }
    else
      webServer.rejectMethod(request);
  }

  void handleRepeatCommand(AsyncWebServerRequest *request) {
    WebRequestMethodComposite method = request->method();
    if (method == AsyncHttp::OPTIONS) { request->send(200, "OK"); return; }
    if(!webServer.isAuthenticated(request, false)) return;
    uint8_t shadeId = 255;
    uint8_t groupId = 255;
    uint8_t stepSize = 0;
    int8_t repeat = -1;
    somfy_commands command = somfy_commands::My;
    if (method == AsyncHttp::GET || method == AsyncHttp::PUT || method == AsyncHttp::POST) {
      if(request->hasArg("shadeId")) shadeId = atoi(request->arg("shadeId").c_str());
      else if(request->hasArg("groupId")) groupId = atoi(request->arg("groupId").c_str());
      if(request->hasArg("command")) command = translateSomfyCommand(request->arg("command"));
      if(request->hasArg("repeat")) repeat = atoi(request->arg("repeat").c_str());
      if(request->hasArg("stepSize")) stepSize = atoi(request->arg("stepSize").c_str());
      if(shadeId == 255 && groupId == 255 && asyncHasBody(request)) {
        DynamicJsonDocument doc(512);
        DeserializationError err = deserializeJson(doc, asyncBodyPtr(request), asyncBodyLen(request));
        if (err) {
          webServer.handleDeserializationError(request, err);
          return;
        }
        else {
          JsonObject obj = doc.as<JsonObject>();
          jget(obj, "shadeId", shadeId);
          jget(obj, "groupId", groupId);
          jget(obj, "stepSize", stepSize);
          if (obj.containsKey("command")) {
              const char *scmd = obj["command"] | "";
              command = translateSomfyCommand(scmd);
          }
          jget(obj, "repeat", repeat);
        }
      }
      if(shadeId != 255) {
        SomfyShade *shade = somfy.getShadeById(shadeId);
        if(!shade) {
          webServer.sendError(request, 500, "Shade reference could not be found.");
          return;
        }
        if(shade->shadeType == shade_types::garage1 && command == somfy_commands::Prog) command = somfy_commands::Toggle;
        if(!shade->isLastCommand(command)) {
          // We are going to send this as a new command.
          shade->sendCommand(command, repeat >= 0 ? repeat : shade->repeats, stepSize);
        }
        else {
          shade->repeatFrame(repeat >= 0 ? repeat : shade->repeats);
        }
        JsonAsyncResponse resp;
        resp.beginResponse(request);
        resp.beginObject();
        shade->toJSONRef(resp, webServer.checkAuth(request, true));
        resp.endObject();
        resp.endResponse();
      }
      else if(groupId != 255) {
        SomfyGroup * group = somfy.getGroupById(groupId);
        if(!group) {
          webServer.sendError(request, 500, "Group reference could not be found.");
          return;
        }
        if(!group->isLastCommand(command)) {
          // We are going to send this as a new command.
          group->sendCommand(command, repeat >= 0 ? repeat : group->repeats, stepSize);
        }
        else
          group->repeatFrame(repeat >= 0 ? repeat : group->repeats);
        JsonAsyncResponse resp;
        resp.beginResponse(request);
        resp.beginObject();
        group->toJSONRef(resp, webServer.checkAuth(request, true));
        resp.endObject();
        resp.endResponse();
      }
    }
    else {
      webServer.rejectMethod(request);
    }
  }

  void handleGroupCommand(AsyncWebServerRequest *request) {
    if(request->method() == AsyncHttp::OPTIONS) { request->send(200, "OK"); return; }
    if(!webServer.isAuthenticated(request, false)) return;
    WebRequestMethodComposite method = request->method();
    uint8_t groupId = 255;
    uint8_t stepSize = 0;
    int8_t repeat = -1;
    uint8_t target = 255;
    somfy_commands command = somfy_commands::My;
    if (method == AsyncHttp::GET || method == AsyncHttp::PUT || method == AsyncHttp::POST) {
      if (request->hasArg("groupId")) {
        groupId = atoi(request->arg("groupId").c_str());
        if (request->hasArg("command")) command = translateSomfyCommand(request->arg("command"));
        else if (request->hasArg("target")) target = atoi(request->arg("target").c_str());
        if(request->hasArg("repeat")) repeat = atoi(request->arg("repeat").c_str());
        if(request->hasArg("stepSize")) stepSize = atoi(request->arg("stepSize").c_str());
      }
      else if (asyncHasBody(request)) {
        DBG_PRINTLN("Sending Group Command");
        if(settings.enableDebugLogs) { Serial.print("Received:"); Serial.println(asyncBodyPtr(request)); }
        DynamicJsonDocument doc(256);
        DeserializationError err = deserializeJson(doc, asyncBodyPtr(request), asyncBodyLen(request));
        if (err) {
          webServer.handleDeserializationError(request, err);
          return;
        }
        else {
          JsonObject obj = doc.as<JsonObject>();
          if(!jget(obj, "groupId", groupId))
           {
            webServer.sendError(request, 500, "No group id was supplied.");
            return;
          }
          if (obj.containsKey("command")) {
            const char *scmd = obj["command"] | "";
            command = translateSomfyCommand(scmd);
          }
          else if (obj.containsKey("target")) target = obj["target"].as<uint8_t>();
          jget(obj, "repeat", repeat);
          jget(obj, "stepSize", stepSize);
        }
      }
      else {
        webServer.sendError(request, 500, "No group object supplied.");
        return;   // Sans ce return, le flux reprenait apres le bloc et posait une SECONDE reponse
      }
      SomfyGroup * group = somfy.getGroupById(groupId);
      if (group) {
        // Send the command to the group.
        bool queued = target <= 100
            ? radioJobs.groupTarget(groupId, (float)target, -1.0f)
            : radioJobs.groupCommand(groupId, command, repeat >= 0 ? repeat : RADIO_REPEAT_DEFAULT, stepSize);
        if(!queued) {
          webServer.sendError(request, 503, "Radio queue full.");
          return;
        }
        JsonAsyncResponse resp;
        resp.beginResponse(request);
        resp.beginObject();
        group->toJSONRef(resp, webServer.checkAuth(request, true));
        resp.endObject();
        resp.endResponse();
      }
      else {
        webServer.sendError(request, 500, "Group with the specified id not found.");
      }
    }
    else
      webServer.rejectMethod(request);
  }

  void handleHomeCommand(AsyncWebServerRequest *request) {
    if(request->method() == AsyncHttp::OPTIONS) { request->send(200, "OK"); return; }
    if(!webServer.isAuthenticated(request, false)) return;
    WebRequestMethodComposite method = request->method();
    if(method != AsyncHttp::PUT && method != AsyncHttp::POST) { webServer.rejectMethod(request); return; }
    if(!asyncHasBody(request)) { webServer.sendError(request, 500, "No command supplied."); return; }
    DynamicJsonDocument doc(256);
    DeserializationError err = deserializeJson(doc, asyncBodyPtr(request), asyncBodyLen(request));
    if(err) { webServer.handleDeserializationError(request, err); return; }
    JsonObject obj = doc.as<JsonObject>();
    const char *scmd = obj["command"] | "";
    somfy_commands cmd;
    if(strcmp(scmd, "up") == 0) cmd = somfy_commands::Up;
    else if(strcmp(scmd, "down") == 0) cmd = somfy_commands::Down;
    else if(strcmp(scmd, "stop") == 0) cmd = somfy_commands::My;
    else { webServer.sendError(request, 400, "Command must be up, down or stop."); return; }
    uint8_t roomId = 255;
    jget(obj, "roomId", roomId);
    if(radioJobs.homeCommand(cmd, roomId) > 0) { webServer.sendError(request, 503, "Radio queue full."); return; }
    request->send(200, _encoding_json, "{\"status\":\"SUCCESS\"}");
  }

  void handleTiltCommand(AsyncWebServerRequest *request) {
    if(request->method() == AsyncHttp::OPTIONS) { request->send(200, "OK"); return; }
    if(!webServer.isAuthenticated(request, false)) return;
    WebRequestMethodComposite method = request->method();
    uint8_t shadeId = 255;
    uint8_t target = 255;
    somfy_commands command = somfy_commands::My;
    if (method == AsyncHttp::GET || method == AsyncHttp::PUT || method == AsyncHttp::POST) {
      if (request->hasArg("shadeId")) {
        shadeId = atoi(request->arg("shadeId").c_str());
        if (request->hasArg("command")) command = translateSomfyCommand(request->arg("command"));
        else if(request->hasArg("target")) target = atoi(request->arg("target").c_str());
      }
      else if (asyncHasBody(request)) {
        DBG_PRINTLN("Sending Shade Tilt Command");
        if(settings.enableDebugLogs) { Serial.print("Received:"); Serial.println(asyncBodyPtr(request)); }
        DynamicJsonDocument doc(256);
        DeserializationError err = deserializeJson(doc, asyncBodyPtr(request), asyncBodyLen(request));
        if (err) {
          webServer.handleDeserializationError(request, err);
          return;
        }
        else {
          JsonObject obj = doc.as<JsonObject>();
          if(!jget(obj, "shadeId", shadeId))
           {
            webServer.sendError(request, 500, "No shade id was supplied.");
            return;   // Sans ce return, le flux reprenait apres le bloc et posait une SECONDE reponse
          }
          if (obj.containsKey("command")) {
            const char *scmd = obj["command"] | "";
            command = translateSomfyCommand(scmd);
          }
          else if(obj.containsKey("target")) {
            target = obj["target"].as<uint8_t>();
          }
        }
      }
      else {
        webServer.sendError(request, 500, "No shade object supplied.");
        return;   // Sans ce return, le flux reprenait apres le bloc et posait une SECONDE reponse
      }
      SomfyShade* shade = somfy.getShadeById(shadeId);
      if (shade) {
        // Send the command to the shade.
        bool queued = target <= 100
            ? radioJobs.shadeTiltTarget(shadeId, shade->transformPosition(target))
            : radioJobs.shadeTilt(shadeId, command);
        if(!queued) {
          webServer.sendError(request, 503, "Radio queue full.");
          return;
        }
        JsonAsyncResponse resp;
        resp.beginResponse(request);
        resp.beginObject();
        shade->toJSONRef(resp, webServer.checkAuth(request, true));
        resp.endObject();
        resp.endResponse();
      }
      else {
        webServer.sendError(request, 500, "Shade with the specified id not found.");
      }
    }
    else
      webServer.rejectMethod(request);
  }

  void handleSetPositions(AsyncWebServerRequest *request) {
    if(request->method() == AsyncHttp::OPTIONS) { request->send(200, "OK"); return; }
    if(!webServer.isAuthenticated(request, false)) return;
    uint8_t shadeId = (request->hasArg("shadeId")) ? atoi(request->arg("shadeId").c_str()) : 255;
    int8_t pos = (request->hasArg("position")) ? atoi(request->arg("position").c_str()) : -1;
    int8_t tiltPos = (request->hasArg("tiltPosition")) ? atoi(request->arg("tiltPosition").c_str()) : -1;
    if(asyncHasBody(request)) {
      DynamicJsonDocument doc(512);
      DeserializationError err = deserializeJson(doc, asyncBodyPtr(request), asyncBodyLen(request));
      if (err) {
        webServer.handleDeserializationError(request, err);
        return;
      }
      else {
        JsonObject obj = doc.as<JsonObject>();
        jget(obj, "shadeId", shadeId);
        jget(obj, "position", pos);
        jget(obj, "tiltPosition", tiltPos);
      }
    }
    if(shadeId != 255) {
      SomfyShade *shade = somfy.getShadeById(shadeId);
      if(shade) {
        if(pos >= 0) shade->target = shade->currentPos = pos;
        if(tiltPos >= 0 && shade->tiltType != tilt_types::none) shade->tiltTarget = shade->currentTiltPos = tiltPos;
        shade->emitState();
        JsonAsyncResponse resp;
        resp.beginResponse(request);
        resp.beginObject();
        shade->toJSON(resp, webServer.checkAuth(request, true));
        resp.endObject();
        resp.endResponse();
      }
      else
        webServer.sendError(request, 500, "An invalid shadeId was provided");
    }
    else {
      webServer.sendError(request, 500, "shadeId was not provided");
    }
  }

  void handleSetSensor(AsyncWebServerRequest *request) {
    if(request->method() == AsyncHttp::OPTIONS) { request->send(200, "OK"); return; }
    if(!webServer.isAuthenticated(request, false)) return;
    uint8_t shadeId = (request->hasArg("shadeId")) ? atoi(request->arg("shadeId").c_str()) : 255;
    uint8_t groupId = (request->hasArg("groupId")) ? atoi(request->arg("groupId").c_str()) : 255;
    int8_t sunny = (request->hasArg("sunny")) ? toBoolean(request->arg("sunny").c_str(), false) ? 1 : 0 : -1;
    int8_t windy = (request->hasArg("windy")) ? atoi(request->arg("windy").c_str()) : -1;
    int8_t repeat = (request->hasArg("repeat")) ? atoi(request->arg("repeat").c_str()) : -1;
    if(asyncHasBody(request)) {
      DynamicJsonDocument doc(512);
      DeserializationError err = deserializeJson(doc, asyncBodyPtr(request), asyncBodyLen(request));
      if (err) {
        webServer.handleDeserializationError(request, err);
        return;
      }
      else {
        JsonObject obj = doc.as<JsonObject>();
        jget(obj, "shadeId", shadeId);
        jget(obj, "groupId", groupId);
        if(obj.containsKey("sunny")) {
          if(obj["sunny"].is<bool>())
            sunny = obj["sunny"].as<bool>() ? 1 : 0;
          else
            sunny = obj["sunny"].as<int8_t>();
        }
        if(obj.containsKey("windy")) {
          if(obj["windy"].is<bool>())
            windy = obj["windy"].as<bool>() ? 1 : 0;
          else
            windy = obj["windy"].as<int8_t>();
        }
        jget(obj, "repeat", repeat);
      }
    }
    if(shadeId != 255) {
      SomfyShade *shade = somfy.getShadeById(shadeId);
      if(shade) {
        if(!radioJobs.shadeSensor(shadeId, windy, sunny, repeat >= 0 ? (uint8_t)repeat : shade->repeats)) {
          webServer.sendError(request, 503, "Radio queue full.");
          return;
        }
        JsonAsyncResponse resp;
        resp.beginResponse(request);
        resp.beginObject();
        shade->toJSON(resp, webServer.checkAuth(request, true));
        resp.endObject();
        resp.endResponse();
      }
      else
        webServer.sendError(request, 500, "An invalid shadeId was provided");

    }
    else if(groupId != 255) {
      SomfyGroup *group = somfy.getGroupById(groupId);
      if(group) {
        if(!radioJobs.groupSensor(groupId, windy, sunny, repeat >= 0 ? (uint8_t)repeat : group->repeats)) {
          webServer.sendError(request, 503, "Radio queue full.");
          return;
        }
        JsonAsyncResponse resp;
        resp.beginResponse(request);
        resp.beginObject();
        group->toJSON(resp, webServer.checkAuth(request, true));
        resp.endObject();
        resp.endResponse();
      }
      else
        webServer.sendError(request, 500, "An invalid groupId was provided");
    }
    else {
      webServer.sendError(request, 500, "shadeId was not provided");
    }
  }

  static void handleSetMyPosition(AsyncWebServerRequest *request) {
    if(request->method() == AsyncHttp::OPTIONS) { request->send(200, "OK"); return; }
    if(!webServer.isAuthenticated(request, true)) return;
    WebRequestMethodComposite method = request->method();
    uint8_t shadeId = 255;
    int8_t pos = -1;
    int8_t tilt = -1;
    bool learn = false;
    if (method == AsyncHttp::GET || method == AsyncHttp::PUT || method == AsyncHttp::POST) {
      if (request->hasArg("shadeId")) {
        shadeId = atoi(request->arg("shadeId").c_str());
        if(request->hasArg("pos")) pos = atoi(request->arg("pos").c_str());
        learn = request->hasArg("learn") && request->arg("learn") == "true";
        if(request->hasArg("tilt")) tilt = atoi(request->arg("tilt").c_str());
      }
      else if (asyncHasBody(request)) {
        DynamicJsonDocument doc(256);
        DeserializationError err = deserializeJson(doc, asyncBodyPtr(request), asyncBodyLen(request));
        if (err) {
          webServer.handleDeserializationError(request, err);
          return;
        }
        else {
          JsonObject obj = doc.as<JsonObject>();
          if(!jget(obj, "shadeId", shadeId))
           {
            // `return` indispensable ici : sans lui, l'exécution continuerait jusqu'à la recherche
            // de l'équipement plus bas, qui émettrait une SECONDE réponse -- et c'est la dernière
            // qui gagne (AsyncWebServerRequest::send() supprime la réponse déjà posée). Le client
            // recevrait donc « Shade with the specified id not found. » au lieu du vrai motif,
            // « No shade id was supplied. ».
            webServer.sendError(request, 500, "No shade id was supplied.");
            return;
          }
          jget(obj, "pos", pos);
          jget(obj, "tilt", tilt);
          learn = obj["learn"] | false;
        }
      }
      else {
        // Même correctif que ci-dessus : la réponse était écrasée par celle de la recherche d'équipement.
        webServer.sendError(request, 500, "No shade object supplied.");
        return;
      }
      SomfyShade* shade = somfy.getShadeById(shadeId);
      if (shade) {
        // `myTiltPos` est la seule valeur qui exprime « garde l'inclinaison favorite actuelle » --
        // un repli sur `myPos` (position favorite de HAUTEUR) alimenterait une INCLINAISON : un
        // /setMyPosition sans champ `tilt` mémoriserait la hauteur favorite comme inclinaison
        // favorite.
        // (Les deux champs sont des float ; la troncature vers int8_t est celle qui existait déjà,
        // et -1.0f -> -1 conserve bien la sémantique « non défini ».)
        if(tilt < 0) tilt = shade->myTiltPos;
        if(shade->tiltType == tilt_types::none) tilt = -1;
        // Accolades ajoutées, et le cas « position absente ou hors bornes » n'est plus silencieux.
        // Sans accolades, seul l'appel à setMyPosition() était gardé -- l'indentation laissait
        // croire que toute la construction de réponse l'était aussi. Le comportement qui en
        // résultait était trompeur : un appel sans `pos` n'enregistrait RIEN et répondait quand
        // même 200 avec l'état de l'équipement, donc comme un succès. On refuse désormais explicitement.
        // L'interface n'est pas concernée, elle envoie toujours les trois champs (cf. 70-somfy.js).
        if(pos < 0 || pos > 100) {
          webServer.sendError(request, 500, "A position between 0 and 100 is required.");
          return;
        }
        if(!shade->supportsMyPosition()) {
          webServer.sendError(request, 500, "This shade type does not support a my position.");
          return;
        }
        // learn : le moteur a déjà sa position My et l'équipement y est arrêté -- on l'enregistre
        // sans rien émettre (cf. SomfyShade::learnMyPosition).
        if(learn) {
          if(!shade->learnMyPosition(shade->transformPosition(pos), tilt >= 0 ? shade->transformPosition(tilt) : -1)) {
            webServer.sendError(request, 500, "The my position can only be learned on an idle shade without simulated my.");
            return;
          }
        }
        else shade->setMyPosition(shade->transformPosition(pos), shade->transformPosition(tilt));
        {
          JsonAsyncResponse resp;
          resp.beginResponse(request);
          resp.beginObject();
          // toJSON() (et non toJSONRef(), qui omet myPos/myTiltPos) : les autres routes de
          // commande de mouvement du fichier renvoient déjà l'état complet, et le client a besoin
          // de myPos/myTiltPos à jour pour rafraîchir son affichage sans attendre une diffusion WS.
          shade->toJSON(resp);
          resp.endObject();
          resp.endResponse();
        }
      }
      else {
        webServer.sendError(request, 500, "Shade with the specified id not found.");
      }
    }
    else
      webServer.rejectMethod(request);
  }

  static void handleSetFavorites(AsyncWebServerRequest *request) {
    if(request->method() == AsyncHttp::OPTIONS) { request->send(200, "OK"); return; }
    if(!webServer.isAuthenticated(request, true)) return;
    if(!asyncHasBody(request)) {
      webServer.sendError(request, 500, "No shade object supplied.");
      return;
    }
    DynamicJsonDocument doc(512);
    DeserializationError err = deserializeJson(doc, asyncBodyPtr(request), asyncBodyLen(request));
    if(err) {
      webServer.handleDeserializationError(request, err);
      return;
    }
    JsonObject obj = doc.as<JsonObject>();
    uint8_t shadeId = 255;
    if(!jget(obj, "shadeId", shadeId)) {
      webServer.sendError(request, 500, "No shade id was supplied.");
      return;
    }
    SomfyShade *shade = somfy.getShadeById(shadeId);
    if(!shade) {
      webServer.sendError(request, 500, "Shade with the specified id not found.");
      return;
    }
    if(obj.containsKey("pos")) SomfyShade::setFavorites(shade->favPos, obj["pos"].as<JsonArray>());
    if(obj.containsKey("tilt")) SomfyShade::setFavorites(shade->favTilt, obj["tilt"].as<JsonArray>());
    somfy.isDirty = true;
    JsonAsyncResponse resp;
    resp.beginResponse(request);
    resp.beginObject();
    shade->toJSON(resp);
    resp.endObject();
    resp.endResponse();
  }
  static void handleSetRollingCode(AsyncWebServerRequest *request) {
    if(request->method() == AsyncHttp::OPTIONS) { request->send(200, "OK"); return; }
    if(!webServer.isAuthenticated(request, true)) return;
    WebRequestMethodComposite method = request->method();
    if (method == AsyncHttp::PUT || method == AsyncHttp::POST) {
      uint8_t shadeId = 255;
      uint8_t groupId = 255;
      uint16_t rollingCode = 0;
      if (asyncHasBody(request)) {
        // Its coming in the body.
        StaticJsonDocument<129> doc;
        DeserializationError err = deserializeJson(doc, asyncBodyPtr(request), asyncBodyLen(request));
        if (err) {
          webServer.handleDeserializationError(request, err);
          return;
        }
        else {
          JsonObject obj = doc.as<JsonObject>();
          jget(obj, "shadeId", shadeId);
          jget(obj, "groupId", groupId);
          jget(obj, "rollingCode", rollingCode);
        }
      }
      else if (request->hasArg("shadeId")) {
        shadeId = atoi(request->arg("shadeId").c_str());
        rollingCode = atoi(request->arg("rollingCode").c_str());
      }
      // Un groupe émet aussi avec son propre compteur (NVS « ShadeCodes », clé de son adresse).
      if (groupId != 255) {
        SomfyGroup* group = somfy.getGroupById(groupId);
        if (!group) {
          webServer.sendError(request, 500, "Group not found to set rolling code");
          return;
        }
        group->setRollingCode(rollingCode);
        JsonAsyncResponse resp;
        resp.beginResponse(request);
        resp.beginObject();
        group->toJSON(resp);
        resp.endObject();
        resp.endResponse();
        return;
      }
      SomfyShade* shade = nullptr;
      if (shadeId != 255) shade = somfy.getShadeById(shadeId);
      if (!shade) {
        webServer.sendError(request, 500, "Shade not found to set rolling code");
      }
      else {
        shade->setRollingCode(rollingCode);
        JsonAsyncResponse resp;
        resp.beginResponse(request);
        resp.beginObject();
        shade->toJSON(resp);
        resp.endObject();
        resp.endResponse();
      }
    }
    // Ces routes sont enregistrées en AsyncHttp::ANY, donc un GET, DELETE, PATCH ou HEAD
    // entrerait ici sans satisfaire aucune condition, et la fonction retournerait SANS qu'aucune
    // réponse ne soit posée. Sous ESPAsyncWebServer la requête n'est alors jamais close : le
    // client attend son propre délai d'expiration, connexion tenue pendant tout ce temps.
    else webServer.rejectMethod(request);
  }

  static void handleSetPaired(AsyncWebServerRequest *request) {
    if(request->method() == AsyncHttp::OPTIONS) { request->send(200, "OK"); return; }
    if(!webServer.isAuthenticated(request, true)) return;
    uint8_t shadeId = 255;
    bool paired = false;
    if(asyncHasBody(request)) {
      DynamicJsonDocument doc(512);
      DeserializationError err = deserializeJson(doc, asyncBodyPtr(request), asyncBodyLen(request));
      if(err) {
          webServer.handleDeserializationError(request, err);
          return;
      }
      else {
        JsonObject obj = doc.as<JsonObject>();
        jget(obj, "shadeId", shadeId);
        jget(obj, "paired", paired);
      }
    }
    else if (request->hasArg("shadeId"))
      shadeId = atoi(request->arg("shadeId").c_str());
    if(request->hasArg("paired"))
      paired = toBoolean(request->arg("paired").c_str(), false);
    SomfyShade* shade = nullptr;
    if (shadeId != 255) shade = somfy.getShadeById(shadeId);
    if (!shade) {
      webServer.sendError(request, 500, "Shade not found to pair");
    }
    else {
      shade->paired = paired;
      shade->save();
      JsonAsyncResponse resp;
      resp.beginResponse(request);
      resp.beginObject();
      shade->toJSON(resp);
      resp.endObject();
      resp.endResponse();
    }
  }

  static void handleUnpairShade(AsyncWebServerRequest *request) {
    if(request->method() == AsyncHttp::OPTIONS) { request->send(200, "OK"); return; }
    if(!webServer.isAuthenticated(request, true)) return;
    WebRequestMethodComposite method = request->method();
    if (method == AsyncHttp::PUT || method == AsyncHttp::POST) {
      uint8_t shadeId = 255;
      if (asyncHasBody(request)) {
        // Its coming in the body.
        DynamicJsonDocument doc(512);
        DeserializationError err = deserializeJson(doc, asyncBodyPtr(request), asyncBodyLen(request));
        if (err) {
          webServer.handleDeserializationError(request, err);
          return;
        }
        else {
          JsonObject obj = doc.as<JsonObject>();
          jget(obj, "shadeId", shadeId);
        }
      }
      else if (request->hasArg("shadeId"))
        shadeId = atoi(request->arg("shadeId").c_str());
      SomfyShade* shade = nullptr;
      if (shadeId != 255) shade = somfy.getShadeById(shadeId);
      if (!shade) {
        webServer.sendError(request, 500, "Shade not found to unpair");
      }
      else {
        if(!radioJobs.shadeCommand(shadeId, somfy_commands::Prog, shade->bitLength == 56 ? 7 : 1)) {
          webServer.sendError(request, 503, "Radio queue full.");
          return;
        }
        shade->paired = false;
        shade->save();
        JsonAsyncResponse resp;
        resp.beginResponse(request);
        resp.beginObject();
        shade->toJSON(resp);
        resp.endObject();
        resp.endResponse();
      }
    }
    // Ces routes sont enregistrées en AsyncHttp::ANY, donc un GET, DELETE, PATCH ou HEAD
    // entrerait ici sans satisfaire aucune condition, et la fonction retournerait SANS qu'aucune
    // réponse ne soit posée. Sous ESPAsyncWebServer la requête n'est alors jamais close : le
    // client attend son propre délai d'expiration, connexion tenue pendant tout ce temps.
    else webServer.rejectMethod(request);
  }

  static bool readListenerBody(AsyncWebServerRequest *request, uint32_t &address, char *name, size_t nameLen);
  // Objet et non plus tableau d'adresses : les noms suivent au même rang. Seule l'interface lit
  // ces réponses ; /controller garde son tableau `repeaters` de nombres.
  static void sendRepeaters(AsyncWebServerRequest *request) {
    JsonAsyncResponse resp;
    resp.beginResponse(request);
    resp.beginObject();
    resp.beginArray("repeaters");
    somfy.toJSONRepeaters(resp);
    resp.endArray();
    resp.beginArray("repeaterNames");
    somfy.toJSONRepeaterNames(resp);
    resp.endArray();
    resp.endObject();
    resp.endResponse();
  }
  static void handleLinkRepeater(AsyncWebServerRequest *request) {
    if(request->method() == AsyncHttp::OPTIONS) { request->send(200, "OK"); return; }
    if(!webServer.isAuthenticated(request, true)) return;
    WebRequestMethodComposite method = request->method();
    if (method == AsyncHttp::PUT || method == AsyncHttp::POST) {
      uint32_t address;
      char name[sizeof(somfy.repeaterNames[0])];
      if(!readListenerBody(request, address, name, sizeof(name))) return;
      bool known = false;
      for(uint8_t i = 0; i < SOMFY_MAX_REPEATERS; i++) known |= somfy.repeaters[i] == address;
      if(!known && somfy.isRemoteAddressInUse(address, 255, 255))
        request->send(500, _encoding_json, "{\"status\":\"DATA\",\"desc\":\"Data Error.\", \"code\":-14}");
      else if(!somfy.linkRepeater(address))
        request->send(500, _encoding_json, "{\"status\":\"DATA\",\"desc\":\"Data Error.\", \"code\":-18}");
      else {
        // linkRepeater() sert aussi au chargement de shades.cfg et ne marque donc rien à écrire.
        somfy.isDirty = true;
        if(name[0]) somfy.renameRepeater(address, name);
        sendRepeaters(request);
      }
    }
    // Ces routes sont enregistrées en AsyncHttp::ANY, donc un GET, DELETE, PATCH ou HEAD
    // entrerait ici sans satisfaire aucune condition, et la fonction retournerait SANS qu'aucune
    // réponse ne soit posée. Sous ESPAsyncWebServer la requête n'est alors jamais close : le
    // client attend son propre délai d'expiration, connexion tenue pendant tout ce temps.
    else webServer.rejectMethod(request);
  }
  static void handleRenameRepeater(AsyncWebServerRequest *request) {
    if(request->method() == AsyncHttp::OPTIONS) { request->send(200, "OK"); return; }
    if(!webServer.isAuthenticated(request, true)) return;
    WebRequestMethodComposite method = request->method();
    if (method == AsyncHttp::PUT || method == AsyncHttp::POST) {
      uint32_t address;
      char name[sizeof(somfy.repeaterNames[0])];
      if(!readListenerBody(request, address, name, sizeof(name))) return;
      if(!somfy.renameRepeater(address, name))
        webServer.sendError(request, 404, "Remote is not repeated.");
      else sendRepeaters(request);
    }
    else webServer.rejectMethod(request);
  }
  // Nom d'une télécommande liée, rattaché à son adresse ; un nom vide l'efface.
  static void handleRenameRemote(AsyncWebServerRequest *request) {
    if(request->method() == AsyncHttp::OPTIONS) { request->send(200, "OK"); return; }
    if(!webServer.isAuthenticated(request, true)) return;
    WebRequestMethodComposite method = request->method();
    if (method == AsyncHttp::PUT || method == AsyncHttp::POST) {
      uint32_t address;
      char name[sizeof(somfy.remoteNames[0].name)];
      if(!readListenerBody(request, address, name, sizeof(name))) return;
      if(!somfy.isLinkedRemote(address)) webServer.sendError(request, 404, "Remote is not linked.");
      else if(!somfy.renameRemote(address, name)) webServer.sendError(request, 409, "No room for another remote name.");
      else {
        JsonAsyncResponse resp;
        resp.beginResponse(request);
        resp.beginObject();
        resp.addElem("address", address);
        resp.addElem("name", somfy.remoteName(address));
        resp.endObject();
        resp.endResponse();
      }
    }
    else webServer.rejectMethod(request);
  }
  static void handleUnlinkRepeater(AsyncWebServerRequest *request) {
    if(request->method() == AsyncHttp::OPTIONS) { request->send(200, "OK"); return; }
    if(!webServer.isAuthenticated(request, true)) return;
    WebRequestMethodComposite method = request->method();
    if (method == AsyncHttp::PUT || method == AsyncHttp::POST) {
      uint32_t address;
      char name[sizeof(somfy.repeaterNames[0])];
      if(!readListenerBody(request, address, name, sizeof(name))) return;
      somfy.unlinkRepeater(address);
      sendRepeaters(request);
    }
    else webServer.rejectMethod(request);
  }

  // --- Télécommandes écoutées ---
  // Même corps pour les trois routes : `address` (ou `remoteAddress`, comme les répéteurs) et
  // `name`. Faux, réponse déjà posée, si le corps est illisible ou l'adresse absente.
  static bool readListenerBody(AsyncWebServerRequest *request, uint32_t &address, char *name, size_t nameLen) {
    address = 0;
    name[0] = '\0';
    if (asyncHasBody(request)) {
      DynamicJsonDocument doc(512);
      DeserializationError err = deserializeJson(doc, asyncBodyPtr(request), asyncBodyLen(request));
      if (err) {
        webServer.handleDeserializationError(request, err);
        return false;
      }
      JsonObject obj = doc.as<JsonObject>();
      if(!jget(obj, "address", address))
       jget(obj, "remoteAddress", address);
      if (obj.containsKey("name")) strlcpyUtf8(name, obj["name"] | "", nameLen);
    }
    else {
      if(request->hasArg("address")) address = strtoul(request->arg("address").c_str(), nullptr, 10);
      if(request->hasArg("name")) strlcpyUtf8(name, request->arg("name").c_str(), nameLen);
    }
    if(address == 0) {
      webServer.sendError(request, 500, "No remote address was supplied.");
      return false;
    }
    return true;
  }
  // Réponse commune : la liste complète, comme /linkRepeater. Ces routes exigent le niveau CONFIG,
  // l'adresse peut donc y figurer en clair.
  static void sendListeners(AsyncWebServerRequest *request) {
    JsonAsyncResponse resp;
    resp.beginResponse(request);
    resp.beginArray();
    somfy.toJSONListeners(resp, true);
    resp.endArray();
    resp.endResponse();
  }
  static void handleLinkListener(AsyncWebServerRequest *request) {
    if(request->method() == AsyncHttp::OPTIONS) { request->send(200, "OK"); return; }
    if(!webServer.isAuthenticated(request, true)) return;
    WebRequestMethodComposite method = request->method();
    if (method == AsyncHttp::PUT || method == AsyncHttp::POST) {
      uint32_t address;
      char name[sizeof(somfy_listener_t::name)];
      if(!readListenerBody(request, address, name, sizeof(name))) return;
      int8_t code = somfy.linkListener(address, name);
      if(code != 0) {
        // Même forme que les erreurs de données de /addShade, pour que le code atteigne le client.
        char buf[80];
        snprintf(buf, sizeof(buf), "{\"status\":\"DATA\",\"desc\":\"Data Error.\", \"code\":%d}", code);
        request->send(500, _encoding_json, buf);
        return;
      }
      somfy.publishListeners();
      sendListeners(request);
    }
    else webServer.rejectMethod(request);
  }
  static void handleRenameListener(AsyncWebServerRequest *request) {
    if(request->method() == AsyncHttp::OPTIONS) { request->send(200, "OK"); return; }
    if(!webServer.isAuthenticated(request, true)) return;
    WebRequestMethodComposite method = request->method();
    if (method == AsyncHttp::PUT || method == AsyncHttp::POST) {
      uint32_t address;
      char name[sizeof(somfy_listener_t::name)];
      if(!readListenerBody(request, address, name, sizeof(name))) return;
      if(!somfy.renameListener(address, name)) {
        webServer.sendError(request, 404, "Remote is not listened.");
        return;
      }
      somfy.publishListeners();
      sendListeners(request);
    }
    else webServer.rejectMethod(request);
  }
  static void handleUnlinkListener(AsyncWebServerRequest *request) {
    if(request->method() == AsyncHttp::OPTIONS) { request->send(200, "OK"); return; }
    if(!webServer.isAuthenticated(request, true)) return;
    WebRequestMethodComposite method = request->method();
    if (method == AsyncHttp::PUT || method == AsyncHttp::POST) {
      uint32_t address;
      char name[sizeof(somfy_listener_t::name)];
      if(!readListenerBody(request, address, name, sizeof(name))) return;
      // Retrait d'une adresse absente : réponse normale, comme /unlinkRepeater. Le but -- qu'elle
      // ne soit plus écoutée -- est atteint.
      somfy.unlinkListener(address);
      somfy.publishListeners();
      sendListeners(request);
    }
    else webServer.rejectMethod(request);
  }

  static void handleUnlinkRemote(AsyncWebServerRequest *request) {
    if(request->method() == AsyncHttp::OPTIONS) { request->send(200, "OK"); return; }
    if(!webServer.isAuthenticated(request, true)) return;
    WebRequestMethodComposite method = request->method();
    if (method == AsyncHttp::PUT || method == AsyncHttp::POST) {
      // We are updating an existing shade by adding a linked remote.
      if (asyncHasBody(request)) {
        DynamicJsonDocument doc(512);
        DeserializationError err = deserializeJson(doc, asyncBodyPtr(request), asyncBodyLen(request));
        if (err) {
          webServer.handleDeserializationError(request, err);
          return;
        }
        else {
          JsonObject obj = doc.as<JsonObject>();
          if (obj.containsKey("shadeId")) {
            SomfyShade* shade = somfy.getShadeById(obj["shadeId"]);
            if (shade) {
              if (obj.containsKey("remoteAddress")) {
                shade->unlinkRemote(obj["remoteAddress"]);
              }
              else {
                webServer.sendError(request, 400, "Remote address not provided.");
                return;   // sans lui, la fiche partait en 200 juste derrière et remplaçait le refus
              }
              JsonAsyncResponse resp;
              resp.beginResponse(request);
              resp.beginObject();
              shade->toJSON(resp);
              resp.endObject();
              resp.endResponse();
            }
            else {
              webServer.sendError(request, 500, "Shade Id not found.");
              return;   // Sans ce return, le flux reprenait apres le bloc et posait une SECONDE reponse
            }
          }
          else {
            webServer.sendError(request, 500, "No shade id was supplied.");
            return;   // Sans ce return, le flux reprenait apres le bloc et posait une SECONDE reponse
          }
        }
      }
      else {
        webServer.sendError(request, 500, "No remote object supplied.");
        return;   // Sans ce return, le flux reprenait apres le bloc et posait une SECONDE reponse
      }
    }
  }

  static void handleLinkRemote(AsyncWebServerRequest *request) {
    if(request->method() == AsyncHttp::OPTIONS) { request->send(200, "OK"); return; }
    if(!webServer.isAuthenticated(request, true)) return;
    WebRequestMethodComposite method = request->method();
    if (method == AsyncHttp::PUT || method == AsyncHttp::POST) {
      // We are updating an existing shade by adding a linked remote.
      if (asyncHasBody(request)) {
        DBG_PRINTLN("Linking a remote");
        DynamicJsonDocument doc(512);
        DeserializationError err = deserializeJson(doc, asyncBodyPtr(request), asyncBodyLen(request));
        if (err) {
          webServer.handleDeserializationError(request, err);
          return;
        }
        else {
          JsonObject obj = doc.as<JsonObject>();
          if (obj.containsKey("shadeId")) {
            SomfyShade* shade = somfy.getShadeById(obj["shadeId"]);
            if (shade) {
              if (!obj.containsKey("remoteAddress")) {
                webServer.sendError(request, 500, "Remote address not provided.");
                return;
              }
              int8_t code = obj.containsKey("rollingCode")
                ? shade->linkRemote(obj["remoteAddress"], obj["rollingCode"])
                : shade->linkRemote(obj["remoteAddress"]);
              if (code != 0) {
                // Répondre 200 avec la fiche inchangée faisait afficher « liée » à l'assistant.
                char buf[80];
                snprintf(buf, sizeof(buf), "{\"status\":\"DATA\",\"desc\":\"Data Error.\", \"code\":%d}", code);
                request->send(500, _encoding_json, buf);
                return;
              }
              JsonAsyncResponse resp;
              resp.beginResponse(request);
              resp.beginObject();
              shade->toJSON(resp);
              resp.endObject();
              resp.endResponse();
            }
            else {
              webServer.sendError(request, 500, "Shade Id not found.");
              return;   // Sans ce return, le flux reprenait apres le bloc et posait une SECONDE reponse
            }
          }
          else {
            webServer.sendError(request, 500, "No shade id was supplied.");
            return;   // Sans ce return, le flux reprenait apres le bloc et posait une SECONDE reponse
          }
        }
      }
      else {
        webServer.sendError(request, 500, "No remote object supplied.");
        return;   // Sans ce return, le flux reprenait apres le bloc et posait une SECONDE reponse
      }
    }
  }

  // VALIDATION AVANT APPLICATION. transceiver_config_t::fromJSON refuse une broche en silence --
  // il n'a aucun canal de retour d'erreur -- et /saveRadio repondait quand meme 200 : l'interface
  // continuait d'afficher une broche que la carte n'avait jamais prise, jusqu'au rechargement de
  // page. On tranche donc ici, la ou l'on peut encore repondre, et rien n'est applique tant que les
  // six broches ne tiennent pas.
  static bool validateRadioPins(JsonObject& obj, String &err) {
    if(!obj.containsKey("config")) return true;
    JsonObject cfg = obj["config"];
    const transceiver_config_t &cur = somfy.transceiver.config;
    struct pin_slot_t { const char *key; const char *label; uint8_t current; radio_pin_role role; };
    const pin_slot_t slots[6] = {
      {"SCKPin",  "SCK",  cur.SCKPin,  radio_pin_role::spi_out},
      {"MOSIPin", "MOSI", cur.MOSIPin, radio_pin_role::spi_out},
      {"CSNPin",  "CSN",  cur.CSNPin,  radio_pin_role::spi_out},
      {"MISOPin", "MISO", cur.MISOPin, radio_pin_role::spi_in},
      {"RXPin",   "RX",   cur.RXPin,   radio_pin_role::spi_in},
      {"TXPin",   "TX",   cur.TXPin,   radio_pin_role::tx_bitbang}
    };
    // Une cle absente laisse la valeur courante : on valide l'etat RESULTANT, pas le seul delta.
    int val[6];
    for(uint8_t i = 0; i < 6; i++)
      val[i] = cfg.containsKey(slots[i].key) ? cfg[slots[i].key].as<int>() : (int)slots[i].current;

    // `extra` porte les champs propres au cas (line2, owner, ownerKey) ; `desc` reste l'anglais du
    // firmware, qui sert de repli tant que la cle ERR_<code> n'existe pas cote dictionnaire et de
    // message lisible pour un client tiers. Le code, lui, est ce que l'interface traduit.
    auto fail = [&err](const char *code, int pin, const char *line, const String &extra, const String &desc) {
      err = String("{\"status\":\"ERROR\",\"code\":\"") + code + "\",\"pin\":" + pin +
            ",\"line\":\"" + line + "\"" + extra + ",\"desc\":\"" + desc + "\"}";
      return false;
    };

    for(uint8_t i = 0; i < 6; i++) {
      const char *code = radioPinFault(val[i], slots[i].role);
      if(!code) continue;
      return fail(code, val[i], slots[i].label, "",
                  String("GPIO") + val[i] + " (" + slots[i].label + ") is " + radioPinFaultText(code) + ".");
    }
    // TX et RX peuvent partager une broche -- GDO0 commun, cf. setGDO0() dans SomfyRadioDriver.
    // Toute autre paire identique est une erreur de saisie.
    for(uint8_t i = 0; i < 6; i++) {
      for(uint8_t j = i + 1; j < 6; j++) {
        if(val[i] != val[j]) continue;
        if(slots[i].role == radio_pin_role::tx_bitbang || slots[j].role == radio_pin_role::tx_bitbang) {
          if(strcmp(slots[i].label, "RX") == 0 || strcmp(slots[j].label, "RX") == 0) continue;
        }
        return fail("RADIO_PIN_DUPLICATED", val[i], slots[i].label,
                    String(",\"line2\":\"") + slots[j].label + "\"",
                    String("GPIO") + val[i] + " is assigned to both " + slots[i].label + " and " + slots[j].label + ".");
      }
    }
    // Occupation par un AUTRE organe. La radio est exclue de la recherche : on est precisement en
    // train de la reaffecter, elle se detecterait comme sa propre occupante.
    for(uint8_t i = 0; i < 6; i++) {
      const char *owner = nullptr;
      // Un équipement porte un NOM saisi par l'utilisateur : il part tel quel dans `owner`, echappe,
      // et l'interface l'interpole. L'Ethernet et le temoin sont des concepts : ils passent par
      // ownerKey, que l'interface traduit.
      if(somfyPinInUse((int8_t)val[i], &owner, false))
        return fail("RADIO_PIN_IN_USE", val[i], slots[i].label,
                    String(",\"owner\":\"") + jsonEscape(owner ? owner : "another device") + "\"",
                    // desc aussi : c'est un champ du MEME corps JSON. N'echapper que `owner`
                    // laissait le nom brut ici et cassait le corps tout autant -- constate sur
                    // materiel avec un equipement nomme Porte "sud".
                    String("GPIO") + val[i] + " (" + slots[i].label + ") is already used by "
                      + jsonEscape(owner ? owner : "another device") + ".");
      if((settings.connType == conn_types_t::ethernet || settings.connType == conn_types_t::ethernetpref)
         && settings.Ethernet.usesPin((uint8_t)val[i]))
        return fail("RADIO_PIN_IN_USE", val[i], slots[i].label,
                    ",\"ownerKey\":\"OWNER_ETHERNET\"",
                    String("GPIO") + val[i] + " (" + slots[i].label + ") is already used by the Ethernet interface.");
      if(statusLed.isEnabled() && statusLed.pin() == (int8_t)val[i])
        return fail("RADIO_PIN_IN_USE", val[i], slots[i].label,
                    ",\"ownerKey\":\"OWNER_LED\"",
                    String("GPIO") + val[i] + " (" + slots[i].label + ") is already used by the status LED.");
    }
    return true;
  }

  static void handleSaveRadio(AsyncWebServerRequest *request) {
    if(request->method() == AsyncHttp::OPTIONS) { request->send(200, "OK"); return; }
    if(!webServer.isAuthenticated(request, true)) return;

    StaticJsonDocument<512> doc;
    if (deserializeJson(doc, asyncBodyPtr(request), asyncBodyLen(request))) { request->send(400, "text/plain", "J-Err"); return; }

    if (request->method() == AsyncHttp::POST || request->method() == AsyncHttp::PUT) {
      JsonObject obj = doc.as<JsonObject>();
      String err;
      if(!validateRadioPins(obj, err)) { request->send(400, _encoding_json, err); return; }
      somfy.transceiver.fromJSON(obj);
      somfy.transceiver.save();

      JsonAsyncResponse resp;
      resp.beginResponse(request);
      resp.beginObject();
      somfy.transceiver.toJSON(resp);
      resp.endObject();
      resp.endResponse();
    } else {
      request->send(405, _encoding_json, "{\"s\":\"ERR\"}");
    }
  }

  static void handleGetRadio(AsyncWebServerRequest *request) {
    if(request->method() == AsyncHttp::OPTIONS) { request->send(200, "OK"); return; }
    if(!webServer.isAuthenticated(request, true)) return;
    JsonAsyncResponse resp;
    resp.beginResponse(request);
    resp.beginObject();
    somfy.transceiver.toJSON(resp);
    resp.endObject();
    resp.endResponse();
  }

  static void handleSendRemoteCommand(AsyncWebServerRequest *request) {
    if(request->method() == AsyncHttp::OPTIONS) { request->send(200, "OK"); return; }
    if(!webServer.isAuthenticated(request, true)) return;
    WebRequestMethodComposite method = request->method();
    if (method == AsyncHttp::GET || method == AsyncHttp::PUT || method == AsyncHttp::POST) {
      somfy_frame_t frame;
      uint8_t repeats = 0;
      if (request->hasArg("address")) {
        frame.remoteAddress = atoi(request->arg("address").c_str());
        if (request->hasArg("encKey")) frame.encKey = atoi(request->arg("encKey").c_str());
        if (request->hasArg("command")) frame.cmd = translateSomfyCommand(request->arg("command"));
        if (request->hasArg("rcode")) frame.rollingCode = atoi(request->arg("rcode").c_str());
        if (request->hasArg("repeats")) repeats = atoi(request->arg("repeats").c_str());
      }
      else if (asyncHasBody(request)) {
        StaticJsonDocument<128> doc;
        DeserializationError err = deserializeJson(doc, asyncBodyPtr(request), asyncBodyLen(request));
        if (err) {
          webServer.handleDeserializationError(request, err);
          return;
        }
        else {
          JsonObject obj = doc.as<JsonObject>();
          String scmd;
          jget(obj, "address", frame.remoteAddress);
          jget(obj, "command", scmd);
          jget(obj, "repeats", repeats);
          jget(obj, "rcode", frame.rollingCode);
          jget(obj, "encKey", frame.encKey);
          frame.cmd = translateSomfyCommand(scmd.c_str());
        }
      }
      if (frame.remoteAddress > 0 && frame.rollingCode > 0) {
        somfy.sendFrame(frame, repeats);
        request->send(200, _encoding_json, "{\"status\":\"SUCCESS\",\"desc\":\"Command Sent\"}");
      }
      else
        webServer.sendError(request, 500, "No address or rolling code provided");
    }
    else {
      // Branche nécessaire : la route est enregistrée en AsyncHttp::ANY, donc un DELETE, PATCH ou
      // HEAD entrerait ici et en ressortirait SANS qu'aucune réponse ne soit posée. Sous
      // ESPAsyncWebServer, une requête sans réponse n'est pas close : le client attend son propre
      // délai d'expiration, connexion tenue pendant tout ce temps. Toutes les autres routes du
      // fichier ferment déjà ce cas.
      webServer.rejectMethod(request);
    }
  }

  static void handleBeginFrequencyScan(AsyncWebServerRequest *request) {
    if(request->method() == AsyncHttp::OPTIONS) { request->send(200, "OK"); return; }
    if(!webServer.isAuthenticated(request, true)) return;
    // Différé vers la tâche principale (cf. SomfyRadioDriver.h) : appeler
    // beginFrequencyScan() ici l'exécuterait sur async_tcp, en parallèle réel de
    // processFrequencyScan() sur loopTask -- deux cœurs sur la même puce radio.
    somfy.transceiver.requestFrequencyScan(true);
    JsonAsyncResponse resp;
    resp.beginResponse(request);
    resp.beginObject();
    somfy.transceiver.toJSON(resp);
    resp.endObject();
    resp.endResponse();
  }

  static void handleEndFrequencyScan(AsyncWebServerRequest *request) {
    if(request->method() == AsyncHttp::OPTIONS) { request->send(200, "OK"); return; }
    if(!webServer.isAuthenticated(request, true)) return;
    somfy.transceiver.requestFrequencyScan(false); // différé, cf. handleBeginFrequencyScan
    JsonAsyncResponse resp;
    resp.beginResponse(request);
    resp.beginObject();
    somfy.transceiver.toJSON(resp);
    resp.endObject();
    resp.endResponse();
  }

  void registerRoutes(AsyncWebServer &server) {
    server.on("/tiltCommand", AsyncHttp::ANY, handleTiltCommand, nullptr, asyncBodyHandler);
    server.on("/repeatCommand", AsyncHttp::ANY, handleRepeatCommand, nullptr, asyncBodyHandler);
    server.on("/shadeCommand", AsyncHttp::ANY, handleShadeCommand, nullptr, asyncBodyHandler);
    server.on("/groupCommand", AsyncHttp::ANY, handleGroupCommand, nullptr, asyncBodyHandler);
    server.on("/homeCommand", AsyncHttp::ANY, handleHomeCommand, nullptr, asyncBodyHandler);
    server.on("/setPositions", AsyncHttp::ANY, handleSetPositions, nullptr, asyncBodyHandler);
    server.on("/setSensor", AsyncHttp::ANY, handleSetSensor, nullptr, asyncBodyHandler);
    server.on("/setMyPosition", AsyncHttp::ANY, handleSetMyPosition, nullptr, asyncBodyHandler);
    server.on("/setFavorites", AsyncHttp::ANY, handleSetFavorites, nullptr, asyncBodyHandler);
    server.on("/setRollingCode", AsyncHttp::ANY, handleSetRollingCode, nullptr, asyncBodyHandler);
    server.on("/setPaired", AsyncHttp::ANY, handleSetPaired, nullptr, asyncBodyHandler);
    server.on("/unpairShade", AsyncHttp::ANY, handleUnpairShade, nullptr, asyncBodyHandler);
    server.on("/linkRepeater", AsyncHttp::ANY, handleLinkRepeater, nullptr, asyncBodyHandler);
    server.on("/unlinkRepeater", AsyncHttp::ANY, handleUnlinkRepeater, nullptr, asyncBodyHandler);
    server.on("/renameRepeater", AsyncHttp::ANY, handleRenameRepeater, nullptr, asyncBodyHandler);
    server.on("/renameRemote", AsyncHttp::ANY, handleRenameRemote, nullptr, asyncBodyHandler);
    server.on("/linkListener", AsyncHttp::ANY, handleLinkListener, nullptr, asyncBodyHandler);
    server.on("/renameListener", AsyncHttp::ANY, handleRenameListener, nullptr, asyncBodyHandler);
    server.on("/unlinkListener", AsyncHttp::ANY, handleUnlinkListener, nullptr, asyncBodyHandler);
    server.on("/unlinkRemote", AsyncHttp::ANY, handleUnlinkRemote, nullptr, asyncBodyHandler);
    server.on("/linkRemote", AsyncHttp::ANY, handleLinkRemote, nullptr, asyncBodyHandler);
    server.on("/saveRadio", AsyncHttp::ANY, handleSaveRadio, nullptr, asyncBodyHandler);
    server.on("/getRadio", AsyncHttp::ANY, handleGetRadio);
    server.on("/sendRemoteCommand", AsyncHttp::ANY, handleSendRemoteCommand, nullptr, asyncBodyHandler);
    server.on("/beginFrequencyScan", AsyncHttp::ANY, handleBeginFrequencyScan);
    server.on("/endFrequencyScan", AsyncHttp::ANY, handleEndFrequencyScan);
  }
}
