---
title: Home
template: home.html
hide:
  - toc
fr_source: 661909328d77
---

## Get started in 4 steps { #get-started }

From the hardware to your first controlled device, in this order:

<div class="grid cards rts-steps" markdown>

-   :material-numeric-1-circle:{ .lg .middle } **[Gather the hardware](hardware/components.md)**

    ---

    An ESP32 module, a CC1101 radio module and 8 Dupont wires. No
    soldering.

-   :material-numeric-2-circle:{ .lg .middle } **[Flash the firmware](tools/web-installer.md)**

    ---

    From the browser, over the USB cable. Nothing to install on the
    computer.

-   :material-numeric-3-circle:{ .lg .middle } **[Connect to the network](v3/controller/network/connection-wizard.md)**

    ---

    A wizard guides the controller's connection to your Wi-Fi or to your
    Ethernet cable.

-   :material-numeric-4-circle:{ .lg .middle } **[Add your devices](v3/home/devices/index.md)**

    ---

    Shutters, blinds, garage doors, gates: pairing, remotes,
    schedules.

</div>

## A controller on v2.x? { #v2-controller }

!!! tip rts-upgrade "Move to v3"

    v3 brings schedules, scenes, a redesigned interface, a rescue firmware
    and many more options. Your v2 backups remain compatible, including
    those from rstrouse's original firmware (from v2.4.6 on).

    [Move from v2 to v3](v3/migration.md){ .md-button .md-button--primary }
    [v2.x documentation](v2/index.md){ .md-button }

## Home Assistant { #home-assistant }

<div class="grid cards" markdown>

-   :material-home-assistant:{ .lg .middle .rts-blue } **A dedicated integration**

    ---

    Your devices are recognized as native Home Assistant covers: voice
    control, automations, and services specific to the RTS protocol. The
    integration is installed from the Marketplace (formerly HACS).

    [:octicons-arrow-right-24: Install the integration](home-assistant/installation.md#marketplace)
    [:octicons-arrow-right-24: Integration documentation](home-assistant/index.md)

</div>

## v3.x documentation { #v3-documentation }

<div class="grid cards rts-steps" markdown>

-   :material-usb-flash-drive:{ .lg .middle } **[Installation](v3/index.md#installation)**

    ---

    Components, web installer, moving from v2 to v3.

-   :material-rocket-launch-outline:{ .lg .middle } **[Getting started](v3/getting-started.md)**

    ---

    From the first power-up to the first device that obeys, in about twenty minutes.

-   :material-view-dashboard-outline:{ .lg .middle } **[Dashboard and home](v3/index.md#tableau-de-bord)**

    ---

    The cards, the virtual remote, the rooms, devices, groups, scenes and schedules.

-   :material-home-assistant:{ .lg .middle } **[Home automation](v3/index.md#domotique)**

    ---

    REST API, MQTT, triggers and Home Assistant.

-   :material-cog-outline:{ .lg .middle } **[Controller](v3/index.md#appareil)**

    ---

    Network, radio, security, preferences and system.

-   :material-lifebuoy:{ .lg .middle } **[Maintenance](v3/index.md#maintenance)**

    ---

    Rescue firmware, logs, restoring a backup.

</div>

## Frequently asked questions { #faq }

??? question "Which firmware version do I have?"

    It is shown in the interface: under **Controller › System** on v3, under
    **System › Firmware** on v2. On 2.x.x,
    follow the [v2.x documentation](v2/index.md); on 3.x.x and later, the
    [v3.x documentation](v3/index.md).

??? question "Is my device compatible?"

    If it is **RTS** (and not io), yes. The models reported by users are
    listed on the [Compatible remotes](hardware/compatible-remotes.md) page
    ([details](faq/device-compatibility.md)).

??? question "Do my original remotes still work?"

    Yes: pairing amounts to adding one more remote. Link them so that the
    position shown stays right
    ([details](faq/remotes.md)).

??? question "A device does not respond"

    First check that the radio is running, then the pairing and the frequency
    ([what to do](faq/device-not-responding.md)).

??? question "An “ESPSomfyRTS” network appeared: what is the address 192.168.4.1?"

    It is your controller's **fallback access point**, which it opens when it cannot find
    your network. Connect to it, open `http://192.168.4.1`, and join your Wi-Fi
    ([details](faq/access-point.md)).

??? question "MQTT or Home Assistant integration?"

    With Home Assistant, the dedicated integration; with another system, MQTT
    ([comparison](faq/mqtt-or-home-assistant.md)).

[All the questions](faq/index.md) · [Get help](help/index.md)

## Going further { #going-further }

<div class="grid cards" markdown>

-   :material-console-line:{ .lg .middle } **[Web installer logs](tools/web-installer.md#logs)**

    ---

    Read what the board says when nothing answers over the network any more.
    Failing that, the [serial port](tools/serial-logs.md) with a classic monitor.

-   :material-map-marker-outline:{ .lg .middle } **[Geolocation](tools/geolocation.md)**

    ---

    The GPS coordinates for schedules at sunrise and sunset.

</div>

## About the project { #about }

This project is a fork of the firmware by
[rstrouse](https://github.com/rstrouse/ESPSomfy-RTS). It keeps the original
RTS protocol and its radio operation, and adds a simplified,
multilingual interface on top of it.

!!! tip "A mistake, a dead link, a confusing explanation?"

    This documentation is alive. Report what is wrong by opening an
    [issue](https://github.com/xkain/ESPSomfy-RTS/issues) — that is what moves
    it forward.
