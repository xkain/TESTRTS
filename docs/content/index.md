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
[boîtiers officiels](boitiers/index.md).
</p>

## Quel tableau de bord avez-vous&nbsp;? { #documentation }

Reconnaissez le vôtre pour ouvrir la bonne documentation.

<div class="rts-lines">
  <a class="rts-line" href="v3/"><span class="rts-line__pic"><img src="assets/accueil/accueil-v3-clair.webp#only-light" alt=""><img src="assets/accueil/accueil-v3-sombre.webp#only-dark" alt=""></span><span class="rts-line__body"><span class="rts-line__eyebrow">Firmware 3.x</span><strong>Documentation v3</strong><span class="rts-line__desc">Barre latérale, cartes dessinées comme vos équipements.</span><span class="rts-line__go">Ouvrir <svg viewBox="0 0 24 24"><path d="M5 12h14M13 6l6 6-6 6"/></svg></span></span></a>
  <a class="rts-line" href="v2/"><span class="rts-line__pic"><img src="assets/accueil/accueil-v2-clair.webp#only-light" alt=""><img src="assets/accueil/accueil-v2-sombre.webp#only-dark" alt=""></span><span class="rts-line__body"><span class="rts-line__eyebrow">Firmware 2.x</span><strong>Documentation v2</strong><span class="rts-line__desc">Bandeau noir, onglets de pièces, boutons ronds bleus.</span><span class="rts-line__go">Ouvrir <svg viewBox="0 0 24 24"><path d="M5 12h14M13 6l6 6-6 6"/></svg></span></span></a>
  <a class="rts-line" href="v3/migration/"><span class="rts-line__pic"><img src="assets/accueil/accueil-migration-clair.webp#only-light" alt=""><img src="assets/accueil/accueil-migration-sombre.webp#only-dark" alt=""></span><span class="rts-line__body"><span class="rts-line__eyebrow">De la v2 à la v3</span><strong>Passer à la v3</strong><span class="rts-line__desc">Plannings, scènes, firmware de secours, et vos sauvegardes v2 restent compatibles.</span><span class="rts-line__go">Ouvrir <svg viewBox="0 0 24 24"><path d="M5 12h14M13 6l6 6-6 6"/></svg></span></span></a>
</div>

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
