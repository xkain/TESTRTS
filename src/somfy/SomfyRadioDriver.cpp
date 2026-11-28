// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2023 Robert Strouse <https://github.com/rstrouse>
// SPDX-FileCopyrightText: 2026 xkain <https://github.com/xkain>
// Additional terms under AGPL-3.0 section 7(b): see LICENSE.ADDITIONAL-TERMS
#include <Arduino.h>
#include <Preferences.h>
#include <ELECHOUSE_CC1101_SRC_DRV.h>
#include <SPI.h>
#include <esp_system.h>
#include <esp_chip_info.h>   // esp_chip_info() -- n'arrive plus par esp_system.h en IDF 5
#include <esp_arduino_version.h>   // ESP_ARDUINO_VERSION_MAJOR -- cf. le cas C6 ci-dessous
#include "ConfigSettings.h"
#include "Utils.h"   // isUsableOutputPin()
#include "Somfy.h"
#include "RadioJobs.h"
#include "Sockets.h"
#include "StatusLed.h"
#include "../JsonHelpers.h"

// Pilote radio CC1101 : files d'attente TX/RX (somfy_tx_queue_t/somfy_rx_queue_t), décodage bas
// niveau des impulsions dans l'ISR (Transceiver::handleReceive), configuration/application des
// paramètres radio (transceiver_config_t) et boucle Transceiver::loop() qui pousse les trames
// reçues vers SomfyShadeController::processFrame(). Extrait de Somfy.cpp : bloc quasi autonome
// (aucune dépendance vers SomfyShade/SomfyGroup, hormis les appels sortants vers somfy.*), et le
// seul endroit du projet où le timing microseconde est critique (handleReceive tourne en ISR
// IRAM_ATTR ; ne pas y ajouter d'appel bloquant ou de digitalWrite hors de sa section dédiée).

extern SomfyShadeController somfy;
extern SocketEmitter sockEmit;
extern ConfigSettings settings;
// Défini (sans static) dans Somfy.cpp, où SomfyRemote::sendCommand() l'utilise comme longueur de
// trame par défaut quand this->bitLength vaut 0 ; transceiver_config_t::apply() ci-dessous le met
// à jour à chaque changement de protocole (56/80 bits). État partagé entre les deux fichiers.
extern uint8_t bit_length;

uint8_t rxmode = 0;  // Indicates whether the radio is in receive mode.  Just to ensure there isn't more than one interrupt hooked.
#define SYMBOL 640
#if defined(ESP8266)
    #define RECEIVE_ATTR ICACHE_RAM_ATTR
#elif defined(ESP32)
    #define RECEIVE_ATTR IRAM_ATTR
#else
    #define RECEIVE_ATTR
#endif
#define TX_QUEUE_DELAY 100

static int interruptPin = 0;

#define TOLERANCE_MIN 0.7
#define TOLERANCE_MAX 1.3

static const uint32_t tempo_wakeup_pulse = 9415;
static const uint32_t tempo_wakeup_min = 9415 * TOLERANCE_MIN;
static const uint32_t tempo_wakeup_max = 9415 * TOLERANCE_MAX;
static const uint32_t tempo_wakeup_silence = 89565;
static const uint32_t tempo_wakeup_silence_min = 89565 * TOLERANCE_MIN;
static const uint32_t tempo_wakeup_silence_max = 89565 * TOLERANCE_MAX;
static const uint32_t tempo_synchro_hw_min = SYMBOL * 4 * TOLERANCE_MIN;
static const uint32_t tempo_synchro_hw_max = SYMBOL * 4 * TOLERANCE_MAX;
static const uint32_t tempo_synchro_sw_min = 4850 * TOLERANCE_MIN;
static const uint32_t tempo_synchro_sw_max = 4850 * TOLERANCE_MAX;
static const uint32_t tempo_half_symbol_min = SYMBOL * TOLERANCE_MIN;
static const uint32_t tempo_half_symbol_max = SYMBOL * TOLERANCE_MAX;
static const uint32_t tempo_symbol_min = SYMBOL * 2 * TOLERANCE_MIN;
static const uint32_t tempo_symbol_max = SYMBOL * 2 * TOLERANCE_MAX;
static const uint32_t tempo_if_gap = 30415;  // Gap between frames


static int16_t  bitMin = SYMBOL * TOLERANCE_MIN;
static somfy_rx_t somfy_rx;
static somfy_rx_queue_t rx_queue;
// length et index[] sont lus-modifiés-écrits par l'ISR (handleReceive) ET par loopTask (pop) : sans
// section critique, length restait > 0 avec tous les index à 255 et pop() rendait un tampon non lu.
static portMUX_TYPE g_rxQueueMux = portMUX_INITIALIZER_UNLOCKED;
static somfy_tx_queue_t tx_queue;
bool somfy_tx_queue_t::pop(somfy_tx_t *tx) {
  // Read the oldest index.
  for(int8_t i = MAX_TX_BUFFER - 1; i >= 0; i--) {
    if(this->index[i] < MAX_TX_BUFFER) {
      uint8_t ndx = this->index[i];
      memcpy(tx, &this->items[ndx], sizeof(somfy_tx_t));
      this->items[ndx].clear();
      if(this->length > 0) this->length--;
      this->index[i] = 255;
      return true;
    }
  }
  return false;
}
void somfy_tx_queue_t::push(somfy_rx_t *rx) { this->push(rx->cpt_synchro_hw, rx->payload, rx->bit_length); }
void somfy_tx_queue_t::push(uint8_t hwsync, uint8_t *payload, uint8_t bit_length) {
  if(this->length >= MAX_TX_BUFFER) {
    // We have overflowed the buffer simply empty the last item
    // in this instance we will simply throw it away.
    uint8_t ndx = this->index[MAX_TX_BUFFER - 1];
    if(ndx < MAX_TX_BUFFER) this->items[ndx].clear();
    this->index[MAX_TX_BUFFER - 1] = 255;
    this->length--;
  }
  uint8_t first = 0;
  // Place this record in the first empty slot.  There will
  // be one since we cleared a space above should there
  // be an overflow.
  for(uint8_t i = 0; i < MAX_TX_BUFFER; i++) {
    if(this->items[i].bit_length == 0) {
      first = i;
      this->items[i].bit_length = bit_length;
      this->items[i].hwsync = hwsync;
      memcpy(&this->items[i].payload, payload, sizeof(this->items[i].payload));
      break;
    }
  }
  // Move the index so that it is the at position 0.  The oldest item will fall off.
  for(uint8_t i = MAX_TX_BUFFER - 1; i > 0; i--) {
    this->index[i] = this->index[i - 1];
  }
  this->length++;
  // When popping from the queue we always pull from the end
  this->index[0] = first;
  this->delay_time = millis() + TX_QUEUE_DELAY; // We do not want to process this frame until a full frame beat has passed.
}
void somfy_rx_queue_t::init() {
  DBG_PRINTLN("Initializing RX Queue");
  for (uint8_t i = 0; i < MAX_RX_BUFFER; i++)
    this->items[i].clear();
  memset(&this->index[0], 0xFF, MAX_RX_BUFFER);
  this->length = 0;
}
bool somfy_rx_queue_t::pop(somfy_rx_t *rx) {
  bool found = false;
  portENTER_CRITICAL(&g_rxQueueMux);
  for(int8_t i = MAX_RX_BUFFER - 1; i >= 0 && !found; i--) {
    if(this->index[i] < MAX_RX_BUFFER) {
      uint8_t ndx = this->index[i];
      memcpy(rx, &this->items[ndx], sizeof(somfy_rx_t));
      this->items[ndx].clear();
      if(this->length > 0) this->length--;
      this->index[i] = 255;
      found = true;
    }
  }
  portEXIT_CRITICAL(&g_rxQueueMux);
  return found;
}

#define TX_FRAME_SILENCE_US 27434
static uint32_t g_lastTxEndUs = 0;

void Transceiver::sendFrame(byte *frame, uint8_t sync, uint8_t bitLength) {
  if(!this->config.enabled) return;
  // Dernière ligne de défense : la boucle d'émission plus bas indexe `frame[i / 8]`
  // pour i allant jusqu'à bitLength, or TOUS les appelants passent un `byte frm[10]` -- soit
  // exactement 80 bits. Une valeur supérieure lit la pile de l'appelant et la diffuse par radio.
  // Les deux sources de bitLength sont désormais validées en amont (SomfyShade::fromJSON et
  // SomfyGroup::fromJSON n'acceptent que 0, 56 ou 80), mais ce plafond ne dépend d'aucune d'elles :
  // il protège aussi tout appelant futur, et le coût est d'une comparaison par trame.
  if(bitLength > 80) bitLength = 80;
  uint32_t pin = 1 << this->config.TXPin;
  if (sync == 2 || sync == 12) {  // Only with the first frame.  Repeats do not get a wakeup pulse.
    // All information online for the wakeup pulse appears to be incorrect.  While there is a wakeup
    // pulse it only sends an initial pulse.  There is no further delay after this.

    // Wake-up pulse
    //Serial.printf("Sending wakeup pulse: %d\n", sync);
    REG_WRITE(GPIO_OUT_W1TS_REG, pin);
    delayMicroseconds(10920);
    //delayMicroseconds(9415);

    // There is no silence after the wakeup pulse.  I tested this with Telis and no silence
    // was detected.  I suspect that for some battery powered shades the shade would go back
    // to sleep from the time of the initial pulse while the silence was occurring.
    REG_WRITE(GPIO_OUT_W1TC_REG, pin);
    delayMicroseconds(7357);
    //delayMicroseconds(9565);
    //delay(80);
  }
  // Depending on the bitness of the protocol we will be sending a different hwsync.
  // 56-bit 2 pulses for the first frame and 7 for the repeats
  // 80-bit 24 pulses for the first frame and 14 pulses for the repeats
  for (int i = 0; i < sync; i++) {
    REG_WRITE(GPIO_OUT_W1TS_REG, pin);
    delayMicroseconds(4 * SYMBOL);
    REG_WRITE(GPIO_OUT_W1TC_REG, pin);
    delayMicroseconds(4 * SYMBOL);
  }
  // Software sync
  REG_WRITE(GPIO_OUT_W1TS_REG, pin);
  //delayMicroseconds(4450); -- Initial timing.
  delayMicroseconds(4850);
  // Start 0
  REG_WRITE(GPIO_OUT_W1TC_REG, pin);
  delayMicroseconds(SYMBOL);
  // Payload starting with the most significant bit.  The frame is always supplied in 80 bits
  // but if the protocol is calling for 56 bits it will only send 56 bits of the frame.
  uint8_t last_bit = 0;
  for (byte i = 0; i < bitLength; i++) {
    if (((frame[i / 8] >> (7 - (i % 8))) & 1) == 1) {
      REG_WRITE(GPIO_OUT_W1TC_REG, pin);
      delayMicroseconds(SYMBOL);
      REG_WRITE(GPIO_OUT_W1TS_REG, pin);
      delayMicroseconds(SYMBOL);
      last_bit = 1;
    } else {
      REG_WRITE(GPIO_OUT_W1TS_REG, pin);
      delayMicroseconds(SYMBOL);
      REG_WRITE(GPIO_OUT_W1TC_REG, pin);
      delayMicroseconds(SYMBOL);
      last_bit = 0;
    }
  }
  // End with a 0 no matter what.  This accommodates the 56-bit protocol by telling the
  // motor that there are no more follow on bits.
  if(last_bit == 0) {
    REG_WRITE(GPIO_OUT_W1TS_REG, pin);
    //delayMicroseconds(SYMBOL);
  }

  // Inter-frame silence for 56-bit protocols are around 34ms.  However, an 80 bit protocol should
  // reduce this by the transmission of SYMBOL * 24 or 15,360us
  REG_WRITE(GPIO_OUT_W1TC_REG, pin);
  g_lastTxEndUs = micros();
  // Below are the original calculations for inter-frame silence.  However, when actually inspecting this from
  // the remote it appears to be closer to 27500us.  The delayMicoseconds call cannot be called with
  // values larger than 16383.
  if(bitLength != 80) {
    delayMicroseconds(TX_FRAME_SILENCE_US / 2);
    delayMicroseconds(TX_FRAME_SILENCE_US / 2);
  }
}
void RECEIVE_ATTR Transceiver::handleReceive() {
    static unsigned long last_time = 0;
    const unsigned long time = micros();
    const unsigned int duration = time - last_time;
    if (duration < bitMin) {
        // The incoming bit is < 448us so it is probably a glitch so blow it off.
        // We need to ignore this bit.
        // REMOVE THIS AFTER WE DETERMINE THAT THE out-of-bounds stuff isn't a problem.  If there are bits
        // from the previous frame then we will capture this data here.
        if(somfy_rx.pulseCount < MAX_TIMINGS && somfy_rx.cpt_synchro_hw > 0) somfy_rx.pulses[somfy_rx.pulseCount++] = duration;
        return;
    }
    last_time = time;
    switch (somfy_rx.status) {
    case waiting_synchro:
        if(somfy_rx.pulseCount < MAX_TIMINGS) somfy_rx.pulses[somfy_rx.pulseCount++] = duration;
        if (duration > tempo_synchro_hw_min && duration < tempo_synchro_hw_max) {
            // We have found a hardware sync bit.  There should be at least 4 of these.
            ++somfy_rx.cpt_synchro_hw;
        }
        else if (duration > tempo_synchro_sw_min && duration < tempo_synchro_sw_max && somfy_rx.cpt_synchro_hw >= 4) {
            // If we have a full hardware sync then we should look for the software sync.  If we have a software sync
            // bit and enough hardware sync bits then we should start receiving data.  It turns out that a 56 bit packet
            // with give 4 or 14 bits of hardware sync.  An 80 bit packet gives 12, 13 or 24 bits of hw sync.  Early on
            // I had some shorter and longer hw syncs but I can no longer repeat this.
            memset(somfy_rx.payload, 0x00, sizeof(somfy_rx.payload));
            somfy_rx.previous_bit = 0x00;
            somfy_rx.waiting_half_symbol = false;
            somfy_rx.cpt_bits = 0;
            // Keep an eye on this as it is possible that we might get fewer or more synchro bits.
            if (somfy_rx.cpt_synchro_hw <= 7) somfy_rx.bit_length = 56;
            else if (somfy_rx.cpt_synchro_hw == 14) somfy_rx.bit_length = 56;
            else if (somfy_rx.cpt_synchro_hw == 13) somfy_rx.bit_length = 80; // The RS485 device sends this sync.
            else if (somfy_rx.cpt_synchro_hw == 12) somfy_rx.bit_length = 80;
            else if (somfy_rx.cpt_synchro_hw > 17) somfy_rx.bit_length = 80;
            else somfy_rx.bit_length = 56;
            //somfy_rx.bit_length = 80;
            somfy_rx.status = receiving_data;
        }
        else {
            // Reset and start looking for hardware sync again.
            somfy_rx.cpt_synchro_hw = 0;
            // Try to capture the wakeup pulse.
            if(duration > tempo_wakeup_min && duration < tempo_wakeup_max)
            {
                memset(&somfy_rx.payload, 0x00, sizeof(somfy_rx.payload));
                somfy_rx.previous_bit = 0x00;
                somfy_rx.waiting_half_symbol = false;
                somfy_rx.cpt_bits = 0;
                somfy_rx.bit_length = 56;
            }
            else if((somfy_rx.pulseCount > 20 && somfy_rx.cpt_synchro_hw == 0) || duration > 250000) {
              somfy_rx.pulseCount = 0;
            }
        }
        break;
    case receiving_data:
        if(somfy_rx.pulseCount < MAX_TIMINGS) somfy_rx.pulses[somfy_rx.pulseCount++] = duration;
        // We should be receiving data at this point.
        if (duration > tempo_symbol_min && duration < tempo_symbol_max && !somfy_rx.waiting_half_symbol) {
            somfy_rx.previous_bit = 1 - somfy_rx.previous_bit;
            // Bits come in high order bit first.
            somfy_rx.payload[somfy_rx.cpt_bits / 8] += somfy_rx.previous_bit << (7 - somfy_rx.cpt_bits % 8);
            ++somfy_rx.cpt_bits;
        }
        else if (duration > tempo_half_symbol_min && duration < tempo_half_symbol_max) {
            if (somfy_rx.waiting_half_symbol) {
                somfy_rx.waiting_half_symbol = false;
                somfy_rx.payload[somfy_rx.cpt_bits / 8] += somfy_rx.previous_bit << (7 - somfy_rx.cpt_bits % 8);
                ++somfy_rx.cpt_bits;
            }
            else {
                somfy_rx.waiting_half_symbol = true;
            }
        }
        else {
            //++somfy_rx.cpt_bits;
            // Start over we are not within our parameters for bit timing.
            memset(&somfy_rx.payload, 0x00, sizeof(somfy_rx.payload));
            somfy_rx.pulseCount = 1;
            somfy_rx.cpt_synchro_hw = 0;
            somfy_rx.previous_bit = 0x00;
            somfy_rx.waiting_half_symbol = false;
            somfy_rx.cpt_bits = 0;
            somfy_rx.bit_length = 56;
            somfy_rx.status = waiting_synchro;
            somfy_rx.pulses[0] = duration;
        }
        break;
    default:
        break;
    }
    if (somfy_rx.status == receiving_data && somfy_rx.cpt_bits >= somfy_rx.bit_length) {
        // Since we are operating within the interrupt all data really needs to be static
        // for the handoff to the frame decoder.  For this reason we are buffering up to
        // 3 total frames.  Althought it may not matter considering the length of a packet
        // will likely not push over the loop timing.  For now lets assume that there
        // may be some pressure on the loop for features.
        portENTER_CRITICAL_ISR(&g_rxQueueMux);
        if(rx_queue.length >= MAX_RX_BUFFER) {
          // We have overflowed the buffer simply empty the last item
          // in this instance we will simply throw it away.
          uint8_t ndx = rx_queue.index[MAX_RX_BUFFER - 1];
          if(ndx < MAX_RX_BUFFER) rx_queue.items[ndx].pulseCount = 0;
          //memset(&this->items[ndx], 0x00, sizeof(somfy_rx_t));
          rx_queue.index[MAX_RX_BUFFER - 1] = 255;
          rx_queue.length--;
        }
        uint8_t first = 0;
        // Place this record in the first empty slot.  There will
        // be one since we cleared a space above should there
        // be an overflow.
        for(uint8_t i = 0; i < MAX_RX_BUFFER; i++) {
          if(rx_queue.items[i].pulseCount == 0) {
            first = i;
            memcpy(&rx_queue.items[i], &somfy_rx, sizeof(somfy_rx_t));
            break;
          }
        }
        // Move the index so that it is the at position 0.  The oldest item will fall off.
        for(uint8_t i = MAX_RX_BUFFER - 1; i > 0; i--) {
          rx_queue.index[i] = rx_queue.index[i - 1];
        }
        rx_queue.length++;
        rx_queue.index[0] = first;
        portEXIT_CRITICAL_ISR(&g_rxQueueMux);
        memset(&somfy_rx.payload, 0x00, sizeof(somfy_rx.payload));
        somfy_rx.cpt_synchro_hw = 0;
        somfy_rx.previous_bit = 0x00;
        somfy_rx.waiting_half_symbol = false;
        somfy_rx.cpt_bits = 0;
        somfy_rx.pulseCount = 0;
        somfy_rx.status = waiting_synchro;
    }
}
float currFreq = 433.0f;
int currRSSI = -100;
float markFreq = 433.0f;
int markRSSI = -100;
uint32_t lastScan = 0;
void Transceiver::beginFrequencyScan() {
  if(this->config.enabled) {
    this->disableReceive();
    rxmode = 3;
    pinMode(this->config.RXPin, INPUT);
    interruptPin = digitalPinToInterrupt(this->config.RXPin);
    ELECHOUSE_cc1101.setRxBW(this->config.rxBandwidth);              // Set the Receive Bandwidth in kHz. Value from 58.03 to 812.50. Default is 812.50 kHz.
    ELECHOUSE_cc1101.SetRx();
    markFreq = currFreq = 433.0f;
    markRSSI = -100;
    ELECHOUSE_cc1101.setMHZ(currFreq);
    DBG_PRINTF("Begin frequency scan on Pin #%d\n", this->config.RXPin);
    attachInterrupt(interruptPin, handleReceive, CHANGE);
    this->emitFrequencyScan();
  }
}
void Transceiver::processFrequencyScan(bool received) {
  if(this->config.enabled && rxmode == 3) {
    if(received) {
      currRSSI = ELECHOUSE_cc1101.getRssi();
      if((long)(markFreq * 100) == (long)(currFreq * 100)) {
        markRSSI = currRSSI;
      }
      else if(currRSSI >-75) {
        if(currRSSI > markRSSI) {
          markRSSI = currRSSI;
          markFreq = currFreq;
        }
      }
    }
    else {
      currRSSI = -100;
    }

    if(millis() - lastScan > 100 && somfy_rx.status == waiting_synchro) {
      lastScan = millis();
      this->emitFrequencyScan();
      currFreq += 0.01f;
      if(currFreq > 434.0f) currFreq = 433.0f;
      ELECHOUSE_cc1101.setMHZ(currFreq);
    }
  }
}
void Transceiver::endFrequencyScan() {
  if(rxmode == 3) {
    rxmode = 0;
    if(interruptPin > 0) detachInterrupt(interruptPin);
    interruptPin = 0;
    this->config.apply();
    this->emitFrequencyScan();
  }
}
void Transceiver::emitFrequencyScan(uint8_t num) {
  JsonSockEvent *json = sockEmit.beginEmit("frequencyScan");
  json->beginObject();
  json->addElem("scanning", rxmode == 3);
  json->addElem("testFreq", currFreq);
  json->addElem("testRSSI", (int32_t)currRSSI);
  json->addElem("frequency", markFreq);
  json->addElem("RSSI", (int32_t)markRSSI);
  json->endObject();
  sockEmit.endEmit(num);
  /*
  char buf[420];
  snprintf(buf, sizeof(buf), "{\"scanning\":%s,\"testFreq\":%f,\"testRSSI\":%d,\"frequency\":%f,\"RSSI\":%d}", rxmode == 3 ? "true" : "false", currFreq, currRSSI, markFreq, markRSSI);
  if(num >= 255) sockEmit.sendToClients("frequencyScan", buf);
  else sockEmit.sendToClient(num, "frequencyScan", buf);
  */
}
bool Transceiver::receive(somfy_rx_t *rx) {
    // Check to see if there is anything in the buffer
    if(rx_queue.length > 0) {
      //Serial.printf("Processing receive %d\n", rx_queue.length);
      if(!rx_queue.pop(rx)) return false;   // rx resterait la pile non initialisée de l'appelant
      this->frame.decodeFrame(rx);
      this->emitFrame(&this->frame, rx);
      return this->frame.valid;
    }
    return false;
}
void Transceiver::emitFrame(somfy_frame_t *frame, somfy_rx_t *rx) {
  if(sockEmit.activeClients(ROOM_EMIT_FRAME) > 0) {
    JsonSockEvent *json = sockEmit.beginEmit("remoteFrame");
    json->beginObject();
    json->addElem("encKey", frame->encKey);
    json->addElem("address", (uint32_t)frame->remoteAddress);
    json->addElem("rcode", (uint32_t)frame->rollingCode);
    json->addElem("command", translateSomfyCommand(frame->cmd));
    json->addElem("rssi", (int32_t)frame->rssi);
    json->addElem("bits", rx->bit_length);
    json->addElem("proto", static_cast<uint8_t>(frame->proto));
    json->addElem("valid", frame->valid);
    json->addElem("sync", frame->hwsync);
    if(frame->cmd == somfy_commands::StepUp || frame->cmd == somfy_commands::StepDown)
      json->addElem("stepSize", frame->stepSize);
    json->beginArray("pulses");
    if(rx) {
      for(uint16_t i = 0; i < rx->pulseCount; i++) {
        json->addElem((uint32_t)rx->pulses[i]);
      }
    }
    json->endArray();
    json->endObject();
    sockEmit.endEmitRoom(ROOM_EMIT_FRAME);
    /*
    ClientSocketEvent evt("remoteFrame");
    char buf[30];
    snprintf(buf, sizeof(buf), "{\"encKey\":%d,", frame->encKey);
    evt.appendMessage(buf);
    snprintf(buf, sizeof(buf), "\"address\":%d,", frame->remoteAddress);
    evt.appendMessage(buf);
    snprintf(buf, sizeof(buf), "\"rcode\":%d,", frame->rollingCode);
    evt.appendMessage(buf);
    snprintf(buf, sizeof(buf), "\"command\":\"%s\",", translateSomfyCommand(frame->cmd));
    evt.appendMessage(buf);
    snprintf(buf, sizeof(buf), "\"rssi\":%d,", frame->rssi);
    evt.appendMessage(buf);
    snprintf(buf, sizeof(buf), "\"bits\":%d,", rx->bit_length);
    evt.appendMessage(buf);
    snprintf(buf, sizeof(buf), "\"proto\":%d,", static_cast<uint8_t>(frame->proto));
    evt.appendMessage(buf);
    snprintf(buf, sizeof(buf), "\"valid\":%s,", frame->valid ? "true" : "false");
    evt.appendMessage(buf);
    snprintf(buf, sizeof(buf), "\"sync\":%d,\"pulses\":[", frame->hwsync);
    evt.appendMessage(buf);

    if(rx) {
      for(uint16_t i = 0; i < rx->pulseCount; i++) {
        snprintf(buf, sizeof(buf), "%s%d", i != 0 ? "," : "", rx->pulses[i]);
        evt.appendMessage(buf);
      }
    }
    evt.appendMessage("]}");
    sockEmit.sendToRoom(ROOM_EMIT_FRAME, &evt);
    */
  }
}
void Transceiver::clearReceived(void) {
    //packet_received = false;
    //memset(receive_buffer, 0x00, sizeof(receive_buffer));
    if(this->config.enabled)
      //attachInterrupt(interruptPin, handleReceive, FALLING);
      attachInterrupt(interruptPin, handleReceive, CHANGE);
}
void Transceiver::enableReceive(void) {
    uint32_t timing = millis();
    if(rxmode > 0) return;
    if(this->config.enabled) {
      rxmode = 1;
      pinMode(this->config.RXPin, INPUT);
      interruptPin = digitalPinToInterrupt(this->config.RXPin);
      // Coût nul : MCSM0 recalibre déjà le synthétiseur à chaque passage IDLE->RX/TX.
      ELECHOUSE_cc1101.SetRx(this->config.rxFrequency);
      //attachInterrupt(interruptPin, handleReceive, FALLING);
      attachInterrupt(interruptPin, handleReceive, CHANGE);
      DBG_PRINTF("Enabled receive on Pin #%d Timing: %ld\n", this->config.RXPin, millis() - timing);
    }
}
void Transceiver::disableReceive(void) {
  rxmode = 0;
  if(interruptPin > 0) detachInterrupt(interruptPin);
  interruptPin = 0;

}
void Transceiver::toJSON(JsonFormatter& json) {
    json.beginObject("config");
    this->config.toJSON(json);
    json.endObject();
    json.addElem("txDropped", radioJobs.dropped());
}
bool Transceiver::fromJSON(JsonObject& obj) {
    if (obj.containsKey("config")) {
      JsonObject objConfig = obj["config"];
      this->config.fromJSON(objConfig);
    }
    return true;
}
bool Transceiver::usesPin(uint8_t pin) {
  if(this->config.enabled) {
    if(this->config.SCKPin == pin ||
      this->config.TXPin == pin ||
      this->config.RXPin == pin ||
      this->config.MOSIPin == pin ||
      this->config.MISOPin == pin ||
      this->config.CSNPin == pin)
      return true;
  }
  return false;
}
bool Transceiver::save() {
    this->config.save();
    this->applyRequested = true;
    return true;
}
bool Transceiver::end() {
    this->disableReceive();
    return true;
}
// Recopie un float du JSON en le bornant au domaine accepté par le CC1101 -- valeur hors plage ou
// non finie => on garde la valeur courante plutôt que d'écrire n'importe quoi dans la radio.
// Cf. le commentaire de fromJSON ci-dessous pour le pourquoi.
static void clampRadioFloat(JsonObject& obj, const char *key, float &dest, float lo, float hi) {
  if(!obj.containsKey(key)) return;
  float v = obj[key].as<float>();
  if(isnan(v) || isinf(v) || v < lo || v > hi) {
    Serial.printf("Radio: %s=%g out of range [%g..%g], value ignored\n", key, v, lo, hi);
    return;
  }
  dest = v;
}
// Idem pour un numéro de broche, mais le test dépend du RÔLE. Un contrôle unique valait pour les
// six et refusait des brochages parfaitement corrects :
//   - TX est bit-bangée par 1 << TXPin dans GPIO_OUT_W1TS_REG (cf. sendFrame) : elle DOIT être une
//     sortie et tenir dans 0-31, sinon le décalage vise le mauvais bit du mauvais registre ;
//   - SCK, MOSI et CSN passent par ELECHOUSE_cc1101.setSpiPin() : sorties, sans aucun plafond ;
//   - MISO et RX ne sont que LUES (setSpiPin pour l'une, pinMode(INPUT)+attachInterrupt pour
//     l'autre) : les broches input-only 34-39 leur conviennent, et c'est précisément ce que
//     l'ancien test rejetait.
// Les exclusions destructrices (flash SPI interne, PSRAM) restent valables pour tous les rôles :
// elles ne relèvent pas de la responsabilité de l'utilisateur mais du plantage immédiat.
// UN SEUL point de decision. La fonction renvoyait la phrase anglaise pendant que l'appelant
// choisissait le code de son cote, sur un test different : quand DEUX raisons s'appliquaient a la
// fois -- GPIO35 est input-only ET au-dessus de 31 -- les deux ne designaient pas le meme motif.
// Elle renvoie desormais le CODE, dont la phrase decoule.
const char *radioPinFault(int v, radio_pin_role role) {
  switch(role) {
    case radio_pin_role::tx_bitbang:
      if(!isUsableOutputPin(v)) return "RADIO_PIN_NOT_OUTPUT";
      if(v > 31) return "RADIO_PIN_TX_TOO_HIGH";
      return nullptr;
    case radio_pin_role::spi_out:
      return isUsableOutputPin(v) ? nullptr : "RADIO_PIN_NOT_OUTPUT";
    case radio_pin_role::spi_in:
      return isUsableInputPin(v) ? nullptr : "RADIO_PIN_NOT_INPUT";
  }
  return "RADIO_PIN_INVALID";
}
const char *radioPinFaultText(const char *code) {
  if(strcmp(code, "RADIO_PIN_NOT_OUTPUT") == 0) return "not usable as an output";
  if(strcmp(code, "RADIO_PIN_NOT_INPUT") == 0) return "not usable as an input";
  if(strcmp(code, "RADIO_PIN_TX_TOO_HIGH") == 0) return "above GPIO31, unusable for the bit-banged TX line";
  return "not a valid pin for this line";
}
static void setRadioPin(JsonObject& obj, const char *key, uint8_t &dest, radio_pin_role role) {
  if(!obj.containsKey(key)) return;
  int v = obj[key].as<int>();
  const char *fault = radioPinFault(v, role);
  if(fault) {
    Serial.printf("Radio: %s=%d %s, value ignored\n", key, v, radioPinFaultText(fault));
    return;
  }
  dest = (uint8_t)v;
}
// Aucune de ces valeurs n'était contrôlée : /saveRadio recopiait le JSON tel quel, le persistait en
// NVS puis l'écrivait dans le CC1101. Trois conséquences, toutes atteignables en une requête :
//   - un `frequency` non borné débordait _numbuff[25] à la sérialisation suivante (cf. _fmtFloat
//     dans WResp.cpp) -- et comme la valeur était persistée, l'appareil replantait à chaque
//     /getRadio, /controller ou /discovery : brique logicielle définitive ;
//   - des numéros de broche arbitraires partaient dans setSpiPin()/setGDO() : écrire sur le flash
//     SPI interne (6-11) plante l'appareil sur-le-champ ;
//   - setMHZ() hors bande ISM 433 est un problème réglementaire, pas seulement technique.
// Les bornes reprennent celles documentées par la bibliothèque ELECHOUSE (cf. les commentaires des
// champs dans SomfyRadioDriver.h). Une valeur refusée est journalisée et laisse le réglage courant
// en place -- fromJSON n'a pas de canal de retour d'erreur, et un refus silencieux vaut mieux
// qu'une radio inutilisable.
void transceiver_config_t::fromJSON(JsonObject& obj) {
    //Serial.print("Deserialize Radio JSON ");
    if(obj.containsKey("type")) {
      uint8_t t = obj["type"].as<uint8_t>();
      // Seules longueurs de trame que le codec sait produire et décoder (cf. encodeFrame/
      // sendFrame) : toute autre valeur ferait émettre une trame tronquée ou lire hors bornes.
      if(t == 56 || t == 80) this->type = t;
      else Serial.printf("Radio: type=%u invalid (56 or 80 expected), value ignored\n", t);
    }
    setRadioPin(obj, "CSNPin", this->CSNPin, radio_pin_role::spi_out);
    setRadioPin(obj, "MISOPin", this->MISOPin, radio_pin_role::spi_in);
    setRadioPin(obj, "MOSIPin", this->MOSIPin, radio_pin_role::spi_out);
    setRadioPin(obj, "RXPin", this->RXPin, radio_pin_role::spi_in);
    setRadioPin(obj, "SCKPin", this->SCKPin, radio_pin_role::spi_out);
    setRadioPin(obj, "TXPin", this->TXPin, radio_pin_role::tx_bitbang);
    clampRadioFloat(obj, "rxBandwidth", this->rxBandwidth, 58.03f, 812.50f);
    // Bande ISM 433 MHz uniquement : le matériel sait aussi faire 300-348 et 779-928, mais ce
    // firmware ne pilote que du RTS/RTW/RTV en 433.
    clampRadioFloat(obj, "frequency", this->frequency, 433.0f, 434.79f);
    clampRadioFloat(obj, "rxFrequency", this->rxFrequency, 433.0f, 434.79f);
    jget(obj, "enabled", this->enabled);
    if(obj.containsKey("txPower")) {
      int p = obj["txPower"].as<int>();
      // Table de puissances admises par setPA() ; hors table, la bibliothèque retombe sur un
      // registre arbitraire.
      static const int8_t allowed[] = {-30, -20, -15, -10, -6, 0, 5, 7, 10, 11, 12};
      bool ok = false;
      for(uint8_t i = 0; i < sizeof(allowed); i++) if(allowed[i] == p) { ok = true; break; }
      if(ok) this->txPower = (int8_t)p;
      else Serial.printf("Radio: txPower=%d not in table, value ignored\n", p);
    }
    if(obj.containsKey("txGap")) this->txGap = (uint16_t)constrain(obj["txGap"].as<int>(), 0, 1000);
    if(obj.containsKey("proto")) this->proto = static_cast<radio_proto>(obj["proto"].as<uint8_t>());
    jget(obj, "radioBoardType", this->radioBoardType);
    DBG_PRINTF("SCK:%u MISO:%u MOSI:%u CSN:%u RX:%u TX:%u\n", this->SCKPin, this->MISOPin, this->MOSIPin, this->CSNPin, this->RXPin, this->TXPin);
}
void transceiver_config_t::toJSON(JsonFormatter &json) {
    json.addElem("type", this->type);
    json.addElem("TXPin", this->TXPin);
    json.addElem("RXPin", this->RXPin);
    json.addElem("SCKPin", this->SCKPin);
    json.addElem("MOSIPin", this->MOSIPin);
    json.addElem("MISOPin", this->MISOPin);
    json.addElem("CSNPin", this->CSNPin);
    json.addElem("rxBandwidth", this->rxBandwidth); // float
    json.addElem("frequency", this->frequency);  // float
    json.addElem("rxFrequency", this->rxFrequency);  // float
    json.addElem("txPower", this->txPower);
    json.addElem("txGap", static_cast<uint32_t>(this->txGap));
    json.addElem("proto", static_cast<uint8_t>(this->proto));
    json.addElem("enabled", this->enabled);
    json.addElem("radioInit", this->radioInit);
    json.addElem("radioBoardType", this->radioBoardType);
}
void transceiver_config_t::save() {
  Preferences pref;  // instance LOCALE -- cf. l'invariant en tete de ConfigSettings.h
    pref.begin("CC1101");
    pref.clear();
    pref.putUChar("type", this->type);
    pref.putUChar("TXPin", this->TXPin);
    pref.putUChar("RXPin", this->RXPin);
    pref.putUChar("SCKPin", this->SCKPin);
    pref.putUChar("MOSIPin", this->MOSIPin);
    pref.putUChar("MISOPin", this->MISOPin);
    pref.putUChar("CSNPin", this->CSNPin);
    pref.putFloat("frequency", this->frequency);  // float
    pref.putFloat("rxFrequency", this->rxFrequency);  // float
    pref.putFloat("rxBandwidth", this->rxBandwidth); // float
    pref.putBool("enabled", this->enabled);
    pref.putBool("radioInit", true);
    pref.putChar("txPower", this->txPower);
    pref.putUShort("txGap", this->txGap);
    pref.putChar("proto", static_cast<uint8_t>(this->proto));
    pref.putUChar("radioBoardType", this->radioBoardType);


    /*
    pref.putBool("internalCCMode", this->internalCCMode);
    pref.putUChar("modulationMode", this->modulationMode);
    pref.putUChar("channel", this->channel);
    pref.putFloat("channelSpacing", this->channelSpacing); // float
    pref.putFloat("rxBandwidth", this->rxBandwidth); // float
    pref.putFloat("dataRate", this->dataRate); // float
    pref.putChar("txPower", this->txPower);
    pref.putUChar("syncMode", this->syncMode);
    pref.putUShort("syncWordHigh", this->syncWordHigh);
    pref.putUShort("syncWordLow", this->syncWordLow);
    pref.putUChar("addrCheckMode", this->addrCheckMode);
    pref.putUChar("checkAddr", this->checkAddr);
    pref.putBool("dataWhitening", this->dataWhitening);
    pref.putUChar("pktFormat", this->pktFormat);
    pref.putUChar("pktLengthMode", this->pktLengthMode);
    pref.putUChar("pktLength", this->pktLength);
    pref.putBool("useCRC", this->useCRC);
    pref.putBool("autoFlushCRC", this->autoFlushCRC);
    pref.putBool("disableDCFilter", this->disableDCFilter);
    pref.putBool("enableManchester", this->enableManchester);
    pref.putBool("enableFEC", this->enableFEC);
    pref.putUChar("minPreambleBytes", this->minPreambleBytes);
    pref.putUChar("pqtThreshold", this->pqtThreshold);
    pref.putBool("appendStatus", this->appendStatus);
    */
    pref.end();

    DBG_PRINT("Save Radio Settings ");
    DBG_PRINTF("SCK:%u MISO:%u MOSI:%u CSN:%u RX:%u TX:%u\n", this->SCKPin, this->MISOPin, this->MOSIPin, this->CSNPin, this->RXPin, this->TXPin);
}
void transceiver_config_t::removeNVSKey(const char *key) {
  Preferences pref;  // instance LOCALE -- cf. l'invariant en tete de ConfigSettings.h
  if(pref.isKey(key)) {
    TRACEF("Removing NVS Key: CC1101.%s\n", key);
    pref.remove(key);
  }
}
void transceiver_config_t::load() {
  Preferences pref;  // instance LOCALE -- cf. l'invariant en tete de ConfigSettings.h
    esp_chip_info_t ci;
    esp_chip_info(&ci);
    switch(ci.model) {
      case esp_chip_model_t::CHIP_ESP32S3:
        TRACELN("Setting S3 Transceiver Defaults...");
        this->TXPin = 15;
        this->RXPin = 14;
        this->MOSIPin = 11;
        this->MISOPin = 13;
        this->SCKPin = 12;
        this->CSNPin = 10;
        break;
      case esp_chip_model_t::CHIP_ESP32S2:
        this->TXPin = 15;
        this->RXPin = 14;
        this->MOSIPin = 35;
        this->MISOPin = 37;
        this->SCKPin = 36;
        this->CSNPin = 34;
        break;
      case esp_chip_model_t::CHIP_ESP32C3:
        this->TXPin = 13;
        this->RXPin = 12;
        this->MOSIPin = 16;
        this->MISOPin = 17;
        this->SCKPin = 15;
        this->CSNPin = 14;
        break;
      // Valeurs calées sur la Waveshare ESP32-C6-Zero (cf. [env:esp32c6] dans platformio.ini), la
      // carte 8 Mo sur laquelle ce socle est éprouvé. Les défauts du Seeed XIAO ESP32C6 qui
      // figuraient ici ont été retirés avec le support 4 Mo.
      //
      // Brochage repris du projet lenoxys/somfy-thread, qui pilote un CC1101 depuis cette MÊME
      // carte : valeurs éprouvées sur son banc plutôt que déduites d'une fiche technique. La
      // correspondance est directe, sans transposition -- ELECHOUSE_cc1101.setGDO(TXPin, RXPin)
      // pose GDO0 puis GDO2, et leur profil note la même convention (GDO0 = TX, GDO2 = RX).
      //
      // Ce qu'il faut ÉVITER sur cette carte : GPIO12/13 sont l'USB D-/D+, GPIO14 le commutateur
      // d'antenne RF embarqué (y câbler la radio, c'est se battre avec la RF du Wi-Fi), GPIO8 la
      // LED RGB adressable, GPIO23 n'est qu'une pastille au dos qu'on ne peut pas câbler, et
      // GPIO24 à 30 portent la flash en boîtier du C6FH8.
      //
      // GPIO4 et GPIO5 sont retenus alors qu'un commentaire précédent les classait parmi les
      // broches de strapping : c'était une erreur. Ce sont MTMS/MTDI, les broches du JTAG externe,
      // libres ici puisque la console passe par l'USB-Serial-JTAG interne. Les broches de strapping
      // du C6 sont 8, 9 et 15, et aucune des six retenues n'en fait partie.
      //
      // Limite assumée : ce switch choisit par MODÈLE DE PUCE, pas par carte. Une autre carte C6
      // de 8 Mo recevra les mêmes défauts, à corriger depuis l'interface. Même compromis que pour
      // les variantes ESP32 déjà là.
#if ESP_ARDUINO_VERSION_MAJOR >= 3
      case esp_chip_model_t::CHIP_ESP32C6:
        this->TXPin = 22;   // GDO0
        this->RXPin = 5;    // GDO2
        this->MOSIPin = 4;
        this->MISOPin = 20;
        this->SCKPin = 19;
        this->CSNPin = 21;
        break;
#endif
      default:
        this->TXPin = 13;
        this->RXPin = 12;
        this->MOSIPin = 23;
        this->MISOPin = 19;
        this->SCKPin = 18;
        this->CSNPin = 5;
        break;
    }
    pref.begin("CC1101");
    this->type = pref.getUChar("type", 56);
    this->TXPin = pref.getUChar("TXPin", this->TXPin);
    this->RXPin = pref.getUChar("RXPin", this->RXPin);
    this->SCKPin = pref.getUChar("SCKPin", this->SCKPin);
    this->MOSIPin = pref.getUChar("MOSIPin", this->MOSIPin);
    this->MISOPin = pref.getUChar("MISOPin", this->MISOPin);
    this->CSNPin = pref.getUChar("CSNPin", this->CSNPin);
    this->frequency = pref.getFloat("frequency", this->frequency);  // float
    // Repli sur frequency : une installation qui ne connaissait qu'un réglage garde exactement son écoute.
    this->rxFrequency = pref.getFloat("rxFrequency", this->frequency);  // float
    this->enabled = pref.getBool("enabled", this->enabled);
    this->txPower = pref.getChar("txPower", this->txPower);
    this->txGap = min<uint16_t>(pref.getUShort("txGap", this->txGap), 1000);
    this->rxBandwidth = pref.getFloat("rxBandwidth", this->rxBandwidth);
    this->proto = static_cast<radio_proto>(pref.getChar("proto", static_cast<uint8_t>(this->proto)));
    #if defined(HARDWARE_BOX_WIFI)
    uint8_t defRadioBoard = 1;
    #elif defined(HARDWARE_BOX_ETH)
    uint8_t defRadioBoard = 2;
    #else
    uint8_t defRadioBoard = 0;
    #endif

    this->radioBoardType = pref.getUChar("radioBoardType", defRadioBoard);
    this->removeNVSKey("deviation");
    this->removeNVSKey("internalCCMode");
    this->removeNVSKey("modulationMode");
    this->removeNVSKey("channel");
    this->removeNVSKey("channelSpacing");
    this->removeNVSKey("dataRate");
    this->removeNVSKey("syncMode");
    this->removeNVSKey("syncWordHigh");
    this->removeNVSKey("syncWordLow");
    this->removeNVSKey("addrCheckMode");
    this->removeNVSKey("checkAddr");
    this->removeNVSKey("dataWhitening");
    this->removeNVSKey("pktFormat");
    this->removeNVSKey("pktLengthMode");
    this->removeNVSKey("pktLength");
    this->removeNVSKey("useCRC");
    this->removeNVSKey("autoFlushCRC");
    this->removeNVSKey("disableDCFilter");
    this->removeNVSKey("enableManchester");
    this->removeNVSKey("enableFEC");
    this->removeNVSKey("minPreambleBytes");
    this->removeNVSKey("pqtThreshold");
    this->removeNVSKey("appendStatus");
    pref.end();
    //this->printBuffer = somfy.transceiver.printBuffer;
}
void transceiver_config_t::apply() {
  Preferences pref;  // instance LOCALE -- cf. l'invariant en tete de ConfigSettings.h
    somfy.transceiver.disableReceive();
    bit_length = this->type;
    if(this->enabled) {
      bool radioInit = true;
      pref.begin("CC1101");
      radioInit = pref.getBool("radioInit", true);
      // If the radio locks up then we can simply reboot and re-enable the radio.
      pref.putBool("radioInit", false);
      this->radioInit = false;
      pref.end();
      if(!radioInit) return;
      DBG_PRINT("Applying radio settings ");
      DBG_PRINTF("Setting Data Pins RX:%u TX:%u\n", this->RXPin, this->TXPin);
      //if(this->TXPin != this->RXPin)
      //  pinMode(this->TXPin, OUTPUT);
      //pinMode(this->RXPin, INPUT);
      // Essentially these call only preform the two functions above.
      if(this->TXPin == this->RXPin)
        ELECHOUSE_cc1101.setGDO0(this->TXPin); // This pin may be shared.
      else
        ELECHOUSE_cc1101.setGDO(this->TXPin, this->RXPin); // GDO0, GDO2
      DBG_PRINTF("Setting SPI Pins SCK:%u MISO:%u MOSI:%u CSN:%u\n", this->SCKPin, this->MISOPin, this->MOSIPin, this->CSNPin);
      ELECHOUSE_cc1101.setSpiPin(this->SCKPin, this->MISOPin, this->MOSIPin, this->CSNPin);
      DBG_PRINTLN("Radio Pins Configured!");
      ELECHOUSE_cc1101.Init();
      ELECHOUSE_cc1101.setCCMode(0);                            // set config for internal transmission mode.
      ELECHOUSE_cc1101.setMHZ(this->rxFrequency);               // L'état de repos est l'écoute ; beginTransmit() réaccorde sur frequency.
      ELECHOUSE_cc1101.setRxBW(this->rxBandwidth);              // Set the Receive Bandwidth in kHz. Value from 58.03 to 812.50. Default is 812.50 kHz.
      ELECHOUSE_cc1101.setPA(this->txPower);                    // Set TxPower. The following settings are possible depending on the frequency band.  (-30  -20  -15  -10  -6    0    5    7    10   11   12) Default is max!
      ELECHOUSE_cc1101.setModulation(2);                        // Set modulation mode. 0 = 2-FSK, 1 = GFSK, 2 = ASK/OOK, 3 = 4-FSK, 4 = MSK.
      ELECHOUSE_cc1101.setManchester(1);                        // Enables Manchester encoding/decoding. 0 = Disable. 1 = Enable.
      ELECHOUSE_cc1101.setPktFormat(3);                         // Format of RX and TX data.
                                                                // 0 = Normal mode, use FIFOs for RX and TX.
                                                                // 1 = Synchronous serial mode, Data in on GDO0 and data out on either of the GDOx pins.
                                                                // 2 = Random TX mode; sends random data using PN9 generator. Used for test. Works as normal mode, setting 0 (00), in RX.
                                                                // 3 = Asynchronous serial mode, Data in on GDO0 and data out on either of the GDOx pins.
      ELECHOUSE_cc1101.setDcFilterOff(0);                       // Disable digital DC blocking filter before demodulator. Only for data rates â‰¤ 250 kBaud The recommended IF frequency changes when the DC blocking is disabled.
                                                                // 1 = Disable (current optimized).
                                                                // 0 = Enable (better sensitivity).
      ELECHOUSE_cc1101.setCrc(0);                               // 1 = CRC calculation in TX and CRC check in RX enabled. 0 = CRC disabled for TX and RX.
      ELECHOUSE_cc1101.setCRC_AF(0);                            // Enable automatic flush of RX FIFO when CRC is not OK. This requires that only one packet is in the RXIFIFO and that packet length is limited to the RX FIFO size.
      ELECHOUSE_cc1101.setSyncMode(4);                          // Combined sync-word qualifier mode.
                                                                // 0 = No preamble/sync.
                                                                // 1 = 16 sync word bits detected.
                                                                // 2 = 16/16 sync word bits detected.
                                                                // 3 = 30/32 sync word bits detected.
                                                                // 4 = No preamble/sync, carrier-sense above threshold.
                                                                // 5 = 15/16 + carrier-sense above threshold.
                                                                // 6 = 16/16 + carrier-sense above threshold.
                                                                // 7 = 30/32 + carrier-sense above threshold.
      ELECHOUSE_cc1101.setAdrChk(0);                            // Controls address check configuration of received packages.
                                                                // 0 = No address check.
                                                                // 1 = Address check, no broadcast.
                                                                // 2 = Address check and 0 (0x00) broadcast.
                                                                // 3 = Address check and 0 (0x00) and 255 (0xFF) broadcast.


      if (!ELECHOUSE_cc1101.getCC1101()) {
          Serial.println("Error setting up the radio");
          this->radioInit = false;
      }
      else {
          DBG_PRINTLN("Successfully set up the radio");
          somfy.transceiver.enableReceive();
          this->radioInit = true;
      }
      pref.begin("CC1101");
      pref.putBool("radioInit", true);
      pref.end();

    }
    else {
      if(this->radioInit) ELECHOUSE_cc1101.setSidle();
      somfy.transceiver.disableReceive();
      this->radioInit = false;
    }
    /*
    ELECHOUSE_cc1101.setChannel(this->channel);               // Set the Channelnumber from 0 to 255. Default is cahnnel 0.
    ELECHOUSE_cc1101.setChsp(this->channelSpacing);           // The channel spacing is multiplied by the channel number CHAN and added to the base frequency in kHz. Value from 25.39 to 405.45. Default is 199.95 kHz.
    ELECHOUSE_cc1101.setDRate(this->dataRate);                // Set the Data Rate in kBaud. Value from 0.02 to 1621.83. Default is 99.97 kBaud!
    ELECHOUSE_cc1101.setSyncMode(this->syncMode);             // Combined sync-word qualifier mode. 0 = No preamble/sync. 1 = 16 sync word bits detected. 2 = 16/16 sync word bits detected. 3 = 30/32 sync word bits detected. 4 = No preamble/sync, carrier-sense above threshold. 5 = 15/16 + carrier-sense above threshold. 6 = 16/16 + carrier-sense above threshold. 7 = 30/32 + carrier-sense above threshold.
    ELECHOUSE_cc1101.setSyncWord(this->syncWordHigh, this->syncWordLow); // Set sync word. Must be the same for the transmitter and receiver. (Syncword high, Syncword low)
    ELECHOUSE_cc1101.setAdrChk(this->addrCheckMode);          // Controls address check configuration of received packages. 0 = No address check. 1 = Address check, no broadcast. 2 = Address check and 0 (0x00) broadcast. 3 = Address check and 0 (0x00) and 255 (0xFF) broadcast.
    ELECHOUSE_cc1101.setAddr(this->checkAddr);                // Address used for packet filtration. Optional broadcast addresses are 0 (0x00) and 255 (0xFF).
    ELECHOUSE_cc1101.setWhiteData(this->dataWhitening);       // Turn data whitening on / off. 0 = Whitening off. 1 = Whitening on.
    ELECHOUSE_cc1101.setPktFormat(this->pktFormat);           // Format of RX and TX data. 0 = Normal mode, use FIFOs for RX and TX. 1 = Synchronous serial mode, Data in on GDO0 and data out on either of the GDOx pins. 2 = Random TX mode; sends random data using PN9 generator. Used for test. Works as normal mode, setting 0 (00), in RX. 3 = Asynchronous serial mode, Data in on GDO0 and data out on either of the GDOx pins.
    ELECHOUSE_cc1101.setLengthConfig(this->pktLengthMode);    // 0 = Fixed packet length mode. 1 = Variable packet length mode. 2 = Infinite packet length mode. 3 = Reserved
    ELECHOUSE_cc1101.setPacketLength(this->pktLength);        // Indicates the packet length when fixed packet length mode is enabled. If variable packet length mode is used, this value indicates the maximum packet length allowed.
    ELECHOUSE_cc1101.setCrc(this->useCRC);                    // 1 = CRC calculation in TX and CRC check in RX enabled. 0 = CRC disabled for TX and RX.
    ELECHOUSE_cc1101.setCRC_AF(this->autoFlushCRC);           // Enable automatic flush of RX FIFO when CRC is not OK. This requires that only one packet is in the RXIFIFO and that packet length is limited to the RX FIFO size.
    ELECHOUSE_cc1101.setDcFilterOff(this->disableDCFilter);   // Disable digital DC blocking filter before demodulator. Only for data rates â‰¤ 250 kBaud The recommended IF frequency changes when the DC blocking is disabled. 1 = Disable (current optimized). 0 = Enable (better sensitivity).
    ELECHOUSE_cc1101.setManchester(this->enableManchester);   // Enables Manchester encoding/decoding. 0 = Disable. 1 = Enable.
    ELECHOUSE_cc1101.setFEC(this->enableFEC);                 // Enable Forward Error Correction (FEC) with interleaving for packet payload (Only supported for fixed packet length mode. 0 = Disable. 1 = Enable.
    ELECHOUSE_cc1101.setPRE(this->minPreambleBytes);          // Sets the minimum number of preamble bytes to be transmitted. Values: 0 : 2, 1 : 3, 2 : 4, 3 : 6, 4 : 8, 5 : 12, 6 : 16, 7 : 24
    ELECHOUSE_cc1101.setPQT(this->pqtThreshold);              // Preamble quality estimator threshold. The preamble quality estimator increases an internal counter by one each time a bit is received that is different from the previous bit, and decreases the counter by 8 each time a bit is received that is the same as the last bit. A threshold of 4âˆ™PQT for this counter is used to gate sync word detection. When PQT=0 a sync word is always accepted.
    ELECHOUSE_cc1101.setAppendStatus(this->appendStatus);     // When enabled, two status bytes will be appended to the payload of the packet. The status bytes contain RSSI and LQI values, as well as CRC OK.
    */
    //somfy.transceiver.printBuffer = this->printBuffer;
}
bool Transceiver::begin() {
    this->config.load();
    this->config.apply();
    rx_queue.init();
    return true;
}
void Transceiver::loop() {
  somfy_rx_t rx;
  // Demandes de scan différées par les handlers web : exécutées ICI, donc sur la tâche
  // principale, la seule qui doive toucher le CC1101 et ses interruptions. `exchange` rend la
  // valeur ET remet la sentinelle en une opération : une seconde demande arrivant d'async_tcp
  // pendant ce tour ne peut pas être perdue silencieusement, elle sera vue au tour suivant.
  if(this->applyRequested.exchange(false)) this->config.apply();
  const uint8_t demande = this->scanRequest.exchange(SCAN_REQ_NONE);
  if(demande == SCAN_REQ_BEGIN) this->beginFrequencyScan();
  else if(demande == SCAN_REQ_END) this->endFrequencyScan();
  if(rxmode == 3) {
    if(this->receive(&rx))
      this->processFrequencyScan(true);
    else
      this->processFrequencyScan(false);
  }
  else if (this->receive(&rx)) {
    // Ici et pas dans handleReceive() : celui-ci est une ISR en IRAM_ATTR, où un digitalWrite sur
    // une broche arbitraire n'a rien à faire. À ce point la trame est décodée et validée, et nous
    // sommes revenus dans la boucle principale.
    if(settings.ledRfBlink) statusLed.blink();
    emitRadioActivity();
    for(uint8_t i = 0; i < SOMFY_MAX_REPEATERS; i++) {
      if(somfy.repeaters[i] == frame.remoteAddress) {
        tx_queue.push(&rx);
        if(settings.enableDebugLogs) Serial.println("Queued repeater frame...");
        break;
      }
    }
    somfy.processListenerFrame(this->frame);
    somfy.processFrame(this->frame, false);
  }
  else {
    somfy.processWaitingFrame();
    // Check to see if there is anything in the buffer
    if(tx_queue.length > 0 && (int32_t)(millis() - tx_queue.delay_time) >= 0 && somfy_rx.cpt_synchro_hw == 0) {
      this->beginTransmit();
      somfy_tx_t tx;

      tx_queue.pop(&tx);
      if(settings.enableDebugLogs) {
        Serial.printf("Sending frame %d - %d-BIT [", tx.hwsync, tx.bit_length);
        for(uint8_t j = 0; j < 10; j++) {
          Serial.print(tx.payload[j]);
          if(j < 9) Serial.print(", ");
        }
        Serial.println("]");
      }
      this->sendFrame(tx.payload, tx.hwsync, tx.bit_length);
      tx_queue.delay_time = millis() + TX_QUEUE_DELAY;

      /*
      while(tx_queue.length > 0 && tx_queue.pop(&tx)) {
        Serial.printf("Sending frame %d - %d-BIT [", tx.hwsync, tx.bit_length);
        for(uint8_t j = 0; j < 10; j++) {
          Serial.print(tx.payload[j]);
          if(j < 9) Serial.print(", ");
        }
        Serial.println("]");
        this->sendFrame(tx.payload, tx.hwsync, tx.bit_length);
      }
      */
      this->endTransmit();
    }
  }
}
somfy_frame_t& Transceiver::lastFrame() { return this->frame; }
// Verrou ÉTROIT de la radio : une salve n'est pas émise depuis une seule tâche.
// SomfyShadeController::sendFrame() est appelée depuis async_tcp
// (/shadeCommand, /groupCommand, MQTT via les handlers web) tandis que Transceiver::loop() et le
// planificateur émettent depuis loopTask -- deux cœurs en parallélisme réel. beginTransmit() coupe
// la réception et endTransmit() la rétablit, mais cette séquence n'est PAS un verrou : deux
// commandes simultanées (Home Assistant + navigateur, ou une règle planifiée pendant une commande
// web) pouvaient entrelacer leurs begin/end et laisser le CC1101 dans un état incohérent.
//
// Pourquoi un verrou et NON un différé vers loopTask, contrairement au scan de fréquence : ici la
// réponse HTTP part APRÈS l'émission, donc un succès affiché signifie que la trame est partie.
// Différer inverserait cette garantie, retombant dans le travers « succès annoncé sans rien
// faire ». Un verrou sérialise sans rien changer à la sémantique : la commande attend son tour,
// émet, puis répond.
//
// RÉCURSIF, comme g_mqttMutex et g_sockMutex : les trois sites begin/end sont appariés sans retour
// anticipé (vérifié), mais un mutex simple transformerait une imbrication introduite plus tard en
// blocage définitif de l'appareil, là où un récursif la laisse passer.
//
// portMAX_DELAY assumé : l'attente est bornée par la durée d'une salve (mesurée 17 à 320 ms selon
// les répétitions). Un délai borné obligerait à choisir, à l'expiration, entre émettre sans le
// verrou -- retour au défaut qu'on corrige -- et abandonner la commande en silence, pire encore.
//
// Pris/rendu INCONDITIONNELLEMENT, hors du `if(config.enabled)` : ce drapeau peut changer entre
// les deux (un /saveRadio concurrent applique la configuration), et la prise doit rester appariée
// quoi qu'il arrive.
//
// ORDRE DES VERROUS : celui-ci est pris AVANT emitRadioActivity(), qui prend g_sockMutex -- donc
// radio puis socket. Aucun chemin inverse n'existe (le traitement des messages WebSocket ne
// commande pas la radio, vérifié), l'ordre est donc cohérent et sans interblocage.
static SemaphoreHandle_t g_radioMutex = xSemaphoreCreateRecursiveMutex();

void Transceiver::beginTransmit() {
    xSemaphoreTakeRecursive(g_radioMutex, portMAX_DELAY);
    // Une salve 80 bits ne se termine par aucun silence : sans ce plancher, la suivante lui serait
    // collée.
    const uint32_t quiet = micros() - g_lastTxEndUs;
    if(quiet < TX_FRAME_SILENCE_US) delay((TX_FRAME_SILENCE_US - quiet) / 1000 + 1);
    // Point de passage unique d'une SALVE (les répétitions bouclent ensuite sur sendFrame), et
    // surtout situé hors de la section à timing critique : sendFrame() enchaîne des
    // delayMicroseconds calibrés, y insérer un digitalWrite fausserait la trame.
    if(settings.ledRfBlink) statusLed.blink();
    emitRadioActivity();
    if(this->config.enabled) {
      this->disableReceive();
      pinMode(this->config.TXPin, OUTPUT);
      digitalWrite(this->config.TXPin, 0);
      ELECHOUSE_cc1101.SetTx(this->config.frequency);
    }
}
bool Transceiver::rxBusy() { return somfy_rx.cpt_synchro_hw > 0; }
void Transceiver::endTransmit() {
    if(this->config.enabled) {
      ELECHOUSE_cc1101.setSidle();
      //delay(100);
      this->enableReceive();
    }
    xSemaphoreGiveRecursive(g_radioMutex);
}
