---
title: v3.x documentation
hide:
  - toc
---

# v3.x documentation

This section covers the **v3.x and later** firmware line. For a device still on v2.x, see the
[v2.x documentation](../v2/index.md).

!!! tip "Start here"

    **[Getting started](premiers-pas.md)**: from the first power-up to the first device that
    obeys, in about twenty minutes, up to the dashboard. Each step links to its detailed page.

## 1. Installation { #installation }

The hardware, then the firmware.

<div class="grid cards" markdown>

-   :material-package-variant-closed:{ .lg .middle } **[Official boxes](materiel/boitiers-officiels.md)**

    ---

    Data sheet of the official boxes, delivered preconfigured.

-   :material-chip:{ .lg .middle } **[Components](../commun/composants.md)**

    ---

    The hardware needed to build a device yourself, board by board.

-   :material-toggle-switch-outline:{ .lg .middle } **[Motor control with GPIO](materiel/controle-moteurs-gpio.md)**

    ---

    Wiring physical buttons and controls to the board's pins.

-   :material-usb-flash-drive:{ .lg .middle } **[Web installer](../outils/installateur-web.md)**

    ---

    **The recommended way**: writes the firmware to the ESP32 over the USB cable, from the
    browser.

-   :material-lifebuoy:{ .lg .middle } **[Fallback installer](../outils/installateur-esphome.md)**

    ---

    If the first one does not work for you: web.esphome.io, step by step.

-   :material-swap-horizontal:{ .lg .middle } **[Moving from v2 to v3](migration.md)**

    ---

    Back up, flash, restore: migrating a device running v2.x.

</div>

## 2. Dashboard { #tableau-de-bord }

The main screen: the getting-started path while the interface is empty, then your groups and
devices as cards.

<div class="grid cards" markdown>

-   :material-home-outline:{ .lg .middle } **[Home page](accueil.md)**

    ---

    The top bar, the menu, and the path the interface shows while it is empty.

-   :material-view-dashboard-outline:{ .lg .middle } **[Dashboard](tableau-de-bord/index.md)**

    ---

    The group and device cards, the rooms column and the whole-house commands.

-   :material-gesture-tap:{ .lg .middle .rts-cat-equipement } **[The control window](tableau-de-bord/fiche-de-commande.md)**

    ---

    What a card opens: the large drawing, the keys, the favorite positions.

-   :material-pencil-outline:{ .lg .middle } **[Customizing the dashboard](tableau-de-bord/personnaliser.md)**

    ---

    The order of the cards and what they show.

-   :material-remote:{ .lg .middle .rts-cat-equipement } **[Virtual remote](tableau-de-bord/telecommande-virtuelle.md)**

    ---

    Control a device as with its real remote: long presses, **Prog**, simultaneous presses.

</div>

## 3. Home { #habitation }

What the device controls, sorted by room, and what it does on its own.

<div class="grid cards" markdown>

-   :material-home-city-outline:{ .lg .middle .rts-cat-systeme } **[Home](habitation/index.md)**

    ---

    Rooms, groups and devices on a single page.

-   :material-door-open:{ .lg .middle .rts-cat-piece } **[Rooms](habitation/pieces.md)**

    ---

    Organize the house by area.

-   :material-window-shutter:{ .lg .middle .rts-cat-equipement } **[Devices](habitation/equipements/index.md)**

    ---

    Shades, curtains, garage doors, gates: guided
    [setup](habitation/equipements/mise-en-service.md), pairing, travel times, linked remotes.

-   :material-group:{ .lg .middle .rts-cat-groupe } **[Groups](habitation/groupes/index.md)**

    ---

    Several devices under a single command.

-   :material-calendar-clock:{ .lg .middle .rts-cat-planning } **[Schedules](habitation/plannings.md)**

    ---

    The commands the device sends on its own, at a set time or at sunrise and sunset.

</div>

## 4. Home automation { #domotique }

<div class="grid cards" markdown>

-   :material-connection:{ .lg .middle .rts-cat-integ } **[Integration options](domotique/index.md)**

    ---

    REST API, MQTT and Home Assistant: an overview.

-   :material-home-assistant:{ .lg .middle .rts-cat-integ } **[Home Assistant](domotique/home-assistant/index.md)**

    ---

    The interface page that presents the integration and explains how to install it.

-   :material-server-network:{ .lg .middle .rts-cat-integ } **[MQTT](domotique/mqtt/index.md)**

    ---

    Connecting the device to an MQTT broker, and the published topics.

-   :material-remote-tv:{ .lg .middle .rts-cat-integ } **[Triggers](domotique/declencheurs.md)**

    ---

    A physical remote turned into an automation button, through MQTT.

-   :material-book-open-variant:{ .lg .middle .rts-cat-integ } **[Home Assistant integration](../home-assistant/index.md)**

    ---

    The services, entities, attributes and events exposed by the `espsomfy_rts_enhanced`
    integration, from discovery to known pitfalls.

</div>

## 5. Controller { #appareil }

<div class="grid cards" markdown>

-   :material-lan-connect:{ .lg .middle .rts-cat-systeme } **[Network](appareil/reseau/index.md)**

    ---

    Wi-Fi or Ethernet, IP address, fallback network, and the
    [connection wizard](appareil/reseau/assistant-de-connexion.md).

-   :material-radio-tower:{ .lg .middle .rts-cat-systeme } **[Radio](appareil/radio/index.md)**

    ---

    Reception, transmission, frame log and repeater; the
    [remote test](appareil/radio/assistant-de-reglages.md) and the
    [frequency scan](appareil/radio/balayage-frequence.md).

-   :material-shield-lock-outline:{ .lg .middle .rts-cat-systeme } **[Security](appareil/securite.md)**

    ---

    Protect access with a PIN code or a password.

-   :material-cog-outline:{ .lg .middle .rts-cat-systeme } **[Preferences](appareil/preferences/index.md)**

    ---

    Language, time zone, location and appearance of the interface.

-   :material-memory:{ .lg .middle .rts-cat-systeme } **[System](appareil/systeme/index.md)**

    ---

    Hardware, updates, status LED, backup, restore, memory and storage.

</div>

## 6. Maintenance { #maintenance }

<div class="grid cards" markdown>

-   :material-lifebuoy:{ .lg .middle } **[Rescue firmware](appareil/systeme/firmware-de-secours.md)**

    ---

    Regain control of a device whose interface no longer responds.

-   :material-console-line:{ .lg .middle } **[Web installer logs](../outils/installateur-web.md#journaux)**

    ---

    **First thing to try** when nothing answers over the network any more: everything the
    board writes on its serial port, timestamped.

-   :material-console:{ .lg .middle } **[Serial port logs](../outils/journaux-port-serie.md)**

    ---

    **As a second resort**, with a classic serial monitor.

-   :material-backup-restore:{ .lg .middle } **[Restoring the system](appareil/systeme/restaurer.md)**

    ---

    Bring back a configuration from a backup file.

-   :material-radio-off:{ .lg .middle .rts-cat-systeme } **[Radio troubleshooting](appareil/radio/depannage.md)**

    ---

    When devices do not obey, or obey badly.

</div>

## 7. Contributing { #contribuer }

Two contributions that do not require building the firmware: [Contributing](contribuer/index.md).

<div class="grid cards" markdown>

-   :material-translate:{ .lg .middle } **[Creating a language pack](contribuer/pack-de-langue.md)**

    ---

    Translate the interface into a new language.

-   :material-draw:{ .lg .middle } **[Drawing a virtual remote](contribuer/telecommande-virtuelle.md)**

    ---

    Add a picture of your remote to the catalog.

</div>

The [online tools](../outils/index.md) work with both lines.
