---
title: Accueil
template: home.html
hide:
  - toc
---

## Démarrer en 4 étapes { #get-started }

Du matériel à votre premier équipement piloté, dans cet ordre&nbsp;:

<div class="grid cards rts-steps" markdown>

-   :material-numeric-1-circle:{ .lg .middle } **[Réunir le matériel](hardware/components.md)**

    ---

    Un module ESP32, un module radio CC1101 et 8 câbles Dupont. Aucune
    soudure.

-   :material-numeric-2-circle:{ .lg .middle } **[Flasher le firmware](tools/web-installer.md)**

    ---

    Depuis le navigateur, par le câble USB. Rien à installer sur
    l'ordinateur.

-   :material-numeric-3-circle:{ .lg .middle } **[Se connecter au réseau](v3/controller/network/connection-wizard.md)**

    ---

    Un assistant guide la connexion de l'appareil à votre Wi-Fi ou à votre
    câble Ethernet.

-   :material-numeric-4-circle:{ .lg .middle } **[Ajouter vos équipements](v3/home/devices/index.md)**

    ---

    Volets, stores, portes de garage, portails&nbsp;: appairage, télécommandes,
    plannings.

</div>

<p class="rts-aside" markdown>
Vous préférez un appareil déjà assemblé et préconfiguré&nbsp;? Voir les
[boîtiers officiels](boitiers/index.md) — fiches
[v3.x](boitiers/fiche-v3.md) et
[v2.x](boitiers/fiche-v2.md).
</p>

## Un appareil en v2.x&nbsp;? { #v2-controller }

!!! tip rts-upgrade "Passez à la v3"

    La v3 apporte les plannings, les scènes, une interface repensée, un
    firmware de secours et de nombreuses options en plus. Vos sauvegardes v2
    restent compatibles, y compris celles du firmware d'origine de rstrouse
    (à partir de la v2.4.6).

    [Passer de la v2 à la v3](v3/migration.md){ .md-button .md-button--primary }
    [Documentation v2.x](v2/index.md){ .md-button }

## Home Assistant { #home-assistant }

<div class="grid cards" markdown>

-   :material-home-assistant:{ .lg .middle .rts-blue } **Une intégration dédiée**

    ---

    Vos équipements sont reconnus comme des volets natifs de Home Assistant&nbsp;:
    pilotage à la voix, automatisations, et des services propres au protocole
    RTS. L'intégration s'installe par le Marketplace (anciennement HACS).

    [:octicons-arrow-right-24: Installer l'intégration](home-assistant/installation.md#marketplace)
    [:octicons-arrow-right-24: Documentation de l'intégration](home-assistant/index.md)

</div>

## Documentation v3.x { #v3-documentation }

<div class="grid cards rts-steps" markdown>

-   :material-usb-flash-drive:{ .lg .middle } **[Installation](v3/index.md#installation)**

    ---

    Boîtiers officiels, composants, installateur web, passage de la v2 à la v3.

-   :material-rocket-launch-outline:{ .lg .middle } **[Premiers pas](v3/getting-started.md)**

    ---

    Du premier allumage au premier équipement qui obéit, en une vingtaine de minutes.

-   :material-view-dashboard-outline:{ .lg .middle } **[Tableau de bord et habitation](v3/index.md#tableau-de-bord)**

    ---

    Les cartes, la télécommande virtuelle, les pièces, équipements, groupes, scènes et plannings.

-   :material-home-assistant:{ .lg .middle } **[Domotique](v3/index.md#domotique)**

    ---

    API REST, MQTT, déclencheurs et Home Assistant.

-   :material-cog-outline:{ .lg .middle } **[Appareil](v3/index.md#appareil)**

    ---

    Réseau, radio, sécurité, préférences et système.

-   :material-lifebuoy:{ .lg .middle } **[Maintenance](v3/index.md#maintenance)**

    ---

    Firmware de secours, journaux, restauration d'une sauvegarde.

</div>

## Questions fréquentes { #faq }

??? question "Quelle version de firmware ai-je&nbsp;?"

    Elle est affichée dans l'interface&nbsp;: sous **Appareil › Système** en v3,
    sous **Système › Firmware** en v2. En 2.x.x,
    suivez la [documentation v2.x](v2/index.md)&nbsp;; en 3.x.x et plus, la
    [documentation v3.x](v3/index.md).

??? question "Mon équipement est-il compatible&nbsp;?"

    S'il est en **RTS** (et pas en io), oui. Les modèles rapportés par les utilisateurs sont
    listés sur la page [Télécommandes compatibles](hardware/compatible-remotes.md)
    ([détail](faq/device-compatibility.md)).

??? question "Mes télécommandes d'origine fonctionnent-elles encore&nbsp;?"

    Oui&nbsp;: l'appairage équivaut à ajouter une télécommande de plus. Liez-les
    pour que la position affichée reste juste
    ([détail](faq/remotes.md)).

??? question "Un équipement ne répond pas"

    Vérifiez d'abord que la radio tourne, puis l'appairage et la fréquence
    ([marche à suivre](faq/device-not-responding.md)).

??? question "Un réseau « ESPSomfyRTS » est apparu : qu'est-ce que l'adresse 192.168.4.1&nbsp;?"

    C'est le **point d'accès de secours** de votre appareil, qu'il ouvre quand il ne trouve pas
    votre réseau. Connectez-vous-y, ouvrez `http://192.168.4.1`, et rejoignez votre Wi-Fi
    ([détail](faq/access-point.md)).

??? question "MQTT ou intégration Home Assistant&nbsp;?"

    Avec Home Assistant, l'intégration dédiée&nbsp;; avec un autre système, MQTT
    ([comparaison](faq/mqtt-or-home-assistant.md)).

[Toutes les questions](faq/index.md) · [Obtenir de l'aide](help/index.md)

## Aller plus loin { #going-further }

<div class="grid cards" markdown>

-   :material-console-line:{ .lg .middle } **[Journaux de l'installateur web](tools/web-installer.md#logs)**

    ---

    Lire ce que dit la carte quand plus rien ne répond par le réseau. À défaut,
    le [port série](tools/serial-logs.md) avec un moniteur classique.

-   :material-map-marker-outline:{ .lg .middle } **[Géolocalisation](tools/geolocation.md)**

    ---

    Les coordonnées GPS pour les programmations au lever et au coucher du
    soleil.

</div>

## À propos du projet { #about }

Ce projet est un fork du firmware de
[rstrouse](https://github.com/rstrouse/ESPSomfy-RTS). Il conserve le protocole
RTS d'origine et son fonctionnement radio, et y ajoute une interface
simplifiée et multilingue.

!!! tip "Une erreur, un lien mort, une explication confuse&nbsp;?"

    Cette documentation est vivante. Signalez ce qui cloche en ouvrant une
    [issue](https://github.com/xkain/ESPSomfy-RTS/issues) — c'est ce qui la
    fait avancer.
