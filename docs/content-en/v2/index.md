---
title: v2.x documentation
hide:
  - toc
fr_source: e23752ae179e
---

# v2.x documentation

This section covers the **v2.x** line of the firmware, from version 2.5.x to 2.6.0 — the one that
runs on the controllers in service today. It takes up the whole of the project's wiki, page by
page.

!!! tip "In which order to read?"

    The sections below follow the order of a new installation: you prepare the hardware, connect
    the controller to the network and the radio, declare the devices, set up the system, then link
    everything to home automation.

## 1. Hardware { #hardware }

Build your own controller.

<div class="grid cards" markdown>

-   :material-chip:{ .lg .middle } **[Components](../hardware/components.md)**

    ---

    The hardware needed to build an ESPSomfy-RTS controller yourself, board by board.

-   :material-toggle-switch-outline:{ .lg .middle } **[Motor control with GPIO](hardware/gpio-motor-control.md)**

    ---

    Wiring buttons and physical controls to the board's pins.

</div>

## 2. Installation { #installation }

Writing the firmware to the board, and starting it for the first time.

<div class="grid cards" markdown>

-   :material-usb-port:{ .lg .middle } **[Installation guide](installation/guide.md)**

    ---

    [Choosing the right image](installation/guide.md#3-télécharger-la-bonne-image),
    [flashing over USB](installation/guide.md#5-flasher-par-usb) and
    [starting up](installation/guide.md#6-premier-démarrage) — including
    [when coming from the rstrouse firmware](installation/guide.md#7-si-vous-veniez-du-firmware-de-rstrouse).

</div>

## 3. Dashboard { #dashboard }

The interface's home screen, where you control your devices.

<div class="grid cards" markdown>

-   :material-view-dashboard-outline:{ .lg .middle } **[Dashboard](dashboard.md)**

    ---

    The interface's home screen:
    [the device cards](dashboard.md#8-les-cartes-déquipement) and
    [the two sliding windows](dashboard.md#9-les-deux-fenêtres-glissantes).

</div>

## 4. Network { #network }

Connecting the controller to your network, over Wi-Fi or Ethernet.

<div class="grid cards" markdown>

-   :material-wifi:{ .lg .middle } **[Connection](configuration/connection.md)**

    ---

    *Network* tab — connecting over
    [Wi-Fi](configuration/connection.md#utiliser-une-connexion-wifi) or
    [Ethernet](configuration/connection.md#utiliser-une-connexion-ethernet),
    and [what to do if the connection
    fails](configuration/connection.md#lappareil-ne-rejoint-pas-mon-wi-fi).

-   :material-ip-network-outline:{ .lg .middle } **[DHCP and static IP](configuration/dhcp-static-ip.md)**

    ---

    Giving the controller an address that no longer changes, by
    [DHCP reservation](configuration/dhcp-static-ip.md#la-bonne-méthode--la-réservation-dhcp)
    or with a
    [static IP](configuration/dhcp-static-ip.md#lip-statique-utilisateurs-avancés).

</div>

## 5. Radio { #radio }

Tuning the radio, and reading what it receives.

<div class="grid cards" markdown>

-   :material-radio-tower:{ .lg .middle } **[Configuring the radio](radio/configure.md)**

    ---

    [GPIO assignment](radio/configure.md#assignation-gpio) and
    [frequency tuning](radio/configure.md#accorder-la-radio), with a
    concrete case when
    [some devices do not respond](radio/configure.md#exemple--6-équipements-sur-8-répondent).

-   :material-text-box-search-outline:{ .lg .middle } **[Radio logs](radio/logs.md)**

    ---

    Reading the frames received,
    [identifying the protocol](radio/logs.md#identifier-le-protocole-colonne-bits)
    of your motors and [troubleshooting the radio](radio/logs.md#guide-de-dépannage).

-   :material-sine-wave:{ .lg .middle } **[Frequency scan](radio/frequency-scan.md)**

    ---

    Measuring the real frequency of a remote.

</div>

## 6. Somfy RTS management { #somfy }

Creating your installation, linking motors and remotes.

<div class="grid cards" markdown>

-   :material-floor-plan:{ .lg .middle } **[Rooms](somfy/rooms.md)**

    ---

    Organizing and dividing your home into zones.

-   :material-window-shutter:{ .lg .middle } **[Devices](somfy/devices.md)**

    ---

    Adding your shutters, blinds or garage doors, and handling
    [pairing](somfy/devices.md#5-appairer-le-moteur),
    [remotes](somfy/devices.md#6-lier-vos-télécommandes-physiques)
    and the [rolling code](somfy/devices.md#8-définir-le-code-tournant).

-   :material-group:{ .lg .middle } **[Groups](somfy/groups.md)**

    ---

    Bringing several devices together behind a single command.

-   :material-signal-distance-variant:{ .lg .middle } **[Repeaters](somfy/repeaters.md)**

    ---

    Extending the range of the radio signal.

-   :material-remote:{ .lg .middle } **[Virtual remote](somfy/virtual-remote.md)**

    ---

    Simulating a physical transmitter from the interface.

</div>

## 7. System { #system }

Hostname, security, firmware and updates.

<div class="grid cards" markdown>

-   :material-cog-outline:{ .lg .middle } **[Options](configuration/options.md)**

    ---

    *System* tab — hostname, time zone, language and look of the interface.

-   :material-lock-outline:{ .lg .middle } **[Security](configuration/security.md)**

    ---

    Protecting access with a PIN or a password, and choosing
    [the scope of protection](configuration/security.md#2-configuration-sécurisée-uniquement).

-   :material-chip:{ .lg .middle } **[Firmware](configuration/firmware.md)**

    ---

    The controller's status,
    [updates](configuration/firmware.md#3-les-mises-à-jour) and
    [backup and restore](configuration/firmware.md#sauvegarde-et-restauration).

-   :material-update:{ .lg .middle } **[Updating](configuration/update.md)**

    ---

    [The files of a release](configuration/update.md#2-les-fichiers-dune-release),
    the [update from GitHub](configuration/update.md#3-github-mise-à-jour)
    and [moving between v2.x.x and v3](configuration/update.md#le-passage-entre-les-v2xx-et-la-v3).

</div>

## 8. Integrations and home automation { #integrations }

Connecting your devices to your servers and applications.

<div class="grid cards" markdown>

-   :material-transit-connection-variant:{ .lg .middle } **[Integrations](integrations/index.md)**

    ---

    [Overview](integrations/index.md#options-de-connectivité-disponibles)
    of the services to other systems, and
    [the REST interface](integrations/index.md#interface-rest-api).

-   :material-swap-horizontal:{ .lg .middle } **[MQTT](integrations/mqtt.md)**

    ---

    [Published topics](integrations/mqtt.md#sujets-publiés-published-topics),
    [subscribed topics](integrations/mqtt.md#sujets-souscrits-subscribed-topics)
    and
    [auto-discovery](integrations/mqtt.md#auto-découverte-mqtt-auto-discovery).

-   :material-home-assistant:{ .lg .middle } **[Home Assistant](../home-assistant/index.md)**

    ---

    [Installation through the Marketplace (formerly HACS)](../home-assistant/installation.md#marketplace)
    of the dedicated integration, and compatibility with the rstrouse one.

</div>

## 9. Maintenance { #maintenance }

<div class="grid cards" markdown>

-   :material-console-line:{ .lg .middle } **[Web installer logs](../tools/web-installer.md#logs)**

    ---

    **First thing to try** when nothing answers over the network any more: the ESPSomfy-RTS web
    installer shows, timestamped, everything the board writes on its serial port.

-   :material-console:{ .lg .middle } **[Serial port logs](../tools/serial-logs.md)**

    ---

    **As a second resort**, with a classic serial monitor, if the installer does not suit you:
    how to read the serial port and what it says.

-   :material-backup-restore:{ .lg .middle } **[Factory Reset](maintenance/factory-reset.md)**

    ---

    Restoring the controller to its original state, in two levels.

-   :material-file-tree:{ .lg .middle } **[Backup file anatomy](maintenance/backup-anatomy.md)**

    ---

    What a `.backup` contains, record by record — and what a partial restore really puts back.

</div>
