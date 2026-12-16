---
title: Documentation v3.x
hide:
  - toc
---

# Documentation v3.x

Cette section couvre la lignée **v3.x et suivantes** du firmware. Pour un appareil resté en v2.x,
voir la [documentation v2.x](../v2/index.md).

!!! tip "Commencer ici"

    **[Premiers pas](premiers-pas.md)** : du premier allumage au premier équipement qui obéit, en
    une vingtaine de minutes, jusqu'au tableau de bord. Chaque étape renvoie à sa page détaillée.

## 1. Installation { #installation }

Le matériel, puis le firmware.

<div class="grid cards" markdown>

-   :material-package-variant-closed:{ .lg .middle } **[Boîtiers officiels](materiel/boitiers-officiels.md)**

    ---

    Fiche technique des boîtiers officiels, livrés préconfigurés.

-   :material-chip:{ .lg .middle } **[Composants](../commun/composants.md)**

    ---

    Le matériel nécessaire pour fabriquer soi-même un appareil, carte par
    carte.

-   :material-toggle-switch-outline:{ .lg .middle } **[Contrôle des moteurs avec GPIO](materiel/controle-moteurs-gpio.md)**

    ---

    Piloter un moteur filaire par des relais, ou une télécommande dont les
    boutons sont câblés, depuis les broches de la carte.

-   :material-usb-flash-drive:{ .lg .middle } **[Installateur web](../outils/installateur-web.md)**

    ---

    **La voie recommandée** : écrit le firmware sur l'ESP32 par le câble USB,
    depuis le navigateur.

-   :material-lifebuoy:{ .lg .middle } **[Installateur de secours](../outils/installateur-esphome.md)**

    ---

    Si le premier ne fonctionne pas pour vous&nbsp;: web.esphome.io, pas à pas.

-   :material-swap-horizontal:{ .lg .middle } **[Passer de la v2 à la v3](migration.md)**

    ---

    Sauvegarder, flasher, restaurer&nbsp;: la migration d'un appareil en v2.x.

</div>

## 2. Tableau de bord { #tableau-de-bord }

L'écran principal : le parcours de démarrage tant que l'interface est vide, puis vos groupes et
vos équipements sous forme de cartes.

<div class="grid cards" markdown>

-   :material-home-outline:{ .lg .middle } **[Page d'accueil](accueil.md)**

    ---

    La barre du haut, le menu, et le parcours qu'affiche l'interface tant qu'elle est vide.

-   :material-view-dashboard-outline:{ .lg .middle } **[Tableau de bord](tableau-de-bord/index.md)**

    ---

    Les cartes de groupes et d'équipements, la colonne des pièces et les commandes de toute la
    maison.

-   :material-gesture-tap:{ .lg .middle .rts-cat-equipement } **[La fenêtre de commande](tableau-de-bord/fiche-de-commande.md)**

    ---

    Ce qu'ouvre une carte : le grand dessin, les touches, les positions favorites.

-   :material-pencil-outline:{ .lg .middle } **[Personnaliser le tableau de bord](tableau-de-bord/personnaliser.md)**

    ---

    L'ordre des cartes et ce qu'elles montrent.

-   :material-remote:{ .lg .middle .rts-cat-equipement } **[Télécommande virtuelle](tableau-de-bord/telecommande-virtuelle.md)**

    ---

    Piloter un équipement comme avec sa vraie télécommande : appuis maintenus, **Prog**, appuis
    simultanés.

</div>

## 3. Habitation { #habitation }

Ce que pilote l'appareil, rangé par pièce, et ce qu'il fait seul.

<div class="grid cards" markdown>

-   :material-home-city-outline:{ .lg .middle .rts-cat-systeme } **[Habitation](habitation/index.md)**

    ---

    Pièces, groupes et équipements sur une seule page.

-   :material-door-open:{ .lg .middle .rts-cat-piece } **[Pièces](habitation/pieces.md)**

    ---

    Organiser la maison par zones.

-   :material-window-shutter:{ .lg .middle .rts-cat-equipement } **[Équipements](habitation/equipements/index.md)**

    ---

    Stores, rideaux, portes de garage, portails&nbsp;: la
    [mise en service](habitation/equipements/creer.md) guidée, l'appairage, les temps de
    course, les télécommandes liées.

-   :material-group:{ .lg .middle .rts-cat-groupe } **[Groupes](habitation/groupes/index.md)**

    ---

    Plusieurs équipements sous une même commande.

-   :material-movie-open-outline:{ .lg .middle .rts-cat-scene } **[Scènes](habitation/scenes/index.md)**

    ---

    Plusieurs équipements, chacun à sa position, en une seule commande.

-   :material-calendar-clock:{ .lg .middle .rts-cat-planning } **[Plannings](habitation/plannings/index.md)**

    ---

    Les commandes et les scènes que l'appareil lance seul, à heure fixe ou au lever et au coucher
    du soleil.

</div>

## 4. Domotique { #domotique }

<div class="grid cards" markdown>

-   :material-connection:{ .lg .middle .rts-cat-integ } **[Options d'intégration](domotique/index.md)**

    ---

    API REST, MQTT et Home Assistant&nbsp;: vue d'ensemble.

-   :material-home-assistant:{ .lg .middle .rts-cat-integ } **[Home Assistant](domotique/home-assistant/index.md)**

    ---

    La page de l'interface qui présente l'intégration et dit comment l'installer.

-   :material-server-network:{ .lg .middle .rts-cat-integ } **[MQTT](domotique/mqtt/index.md)**

    ---

    Relier l'appareil à un courtier MQTT, et les topics publiés.

-   :material-remote-tv:{ .lg .middle .rts-cat-integ } **[Déclencheurs](domotique/declencheurs.md)**

    ---

    Une télécommande physique devenue bouton d'automatisation, par Home Assistant ou MQTT.

-   :material-api:{ .lg .middle .rts-cat-integ } **[API REST](domotique/api.md)**

    ---

    Piloter l'appareil par de simples requêtes HTTP, depuis n'importe quel système domotique.

-   :material-book-open-variant:{ .lg .middle .rts-cat-integ } **[Intégration Home Assistant](../home-assistant/index.md)**

    ---

    Les services, entités, attributs et événements exposés par l'intégration
    `espsomfy_rts_enhanced`, de la découverte aux pièges connus.

</div>

## 5. Appareil { #appareil }

<div class="grid cards" markdown>

-   :material-lan-connect:{ .lg .middle .rts-cat-systeme } **[Réseau](appareil/reseau/index.md)**

    ---

    Wi-Fi ou Ethernet, adresse IP, réseau de secours, et l'[assistant de
    connexion](appareil/reseau/assistant-de-connexion.md).

-   :material-radio-tower:{ .lg .middle .rts-cat-systeme } **[Radio](appareil/radio/index.md)**

    ---

    Réception, émission, journal des trames et répéteur&nbsp;; le
    [test des télécommandes](appareil/radio/assistant-de-reglages.md) et le
    [balayage de fréquence](appareil/radio/balayage-frequence.md).

-   :material-shield-lock-outline:{ .lg .middle .rts-cat-systeme } **[Sécurité](appareil/securite.md)**

    ---

    Protéger l'accès par un code PIN ou un mot de passe.

-   :material-cog-outline:{ .lg .middle .rts-cat-systeme } **[Préférences](appareil/preferences/index.md)**

    ---

    Langue, fuseau horaire, position géographique et apparence de l'interface.

-   :material-memory:{ .lg .middle .rts-cat-systeme } **[Système](appareil/systeme/index.md)**

    ---

    Mises à jour, sauvegarde, état du matériel et de la mémoire, témoin LED, dépannage.

</div>

## 6. Maintenance { #maintenance }

<div class="grid cards" markdown>

-   :material-lifebuoy:{ .lg .middle } **[Firmware de secours](appareil/systeme/firmware-de-secours.md)**

    ---

    Reprendre la main sur un appareil dont l'interface ne répond plus.

-   :material-console-line:{ .lg .middle } **[Journaux de l'installateur web](../outils/installateur-web.md#journaux)**

    ---

    **Premier réflexe** quand plus rien ne répond par le réseau : tout ce que
    la carte écrit sur son port série, horodaté.

-   :material-console:{ .lg .middle } **[Journaux du port série](../outils/journaux-port-serie.md)**

    ---

    **En second recours**, avec un moniteur série classique.

-   :material-backup-restore:{ .lg .middle } **[Restaurer le système](appareil/systeme/restaurer.md)**

    ---

    Rétablir une configuration depuis un fichier de sauvegarde.

-   :material-radio-off:{ .lg .middle .rts-cat-systeme } **[Dépannage radio](appareil/radio/depannage.md)**

    ---

    Quand des équipements n'obéissent pas, ou mal.

</div>

## 7. Contribuer { #contribuer }

Deux contributions qui ne demandent pas de compiler le firmware, et la compilation pour ceux qui
le veulent : [Contribuer](contribuer/index.md).

<div class="grid cards" markdown>

-   :material-translate:{ .lg .middle } **[Créer un pack de langue](contribuer/pack-de-langue.md)**

    ---

    Traduire l'interface dans une nouvelle langue.

-   :material-draw:{ .lg .middle } **[Dessiner une télécommande virtuelle](contribuer/telecommande-virtuelle.md)**

    ---

    Ajouter au catalogue l'image de votre télécommande.

-   :material-hammer-wrench:{ .lg .middle } **[Compiler le firmware](contribuer/compiler.md)**

    ---

    Construire le firmware soi-même, pour essayer une modification ou suivre la branche `main`.

</div>

Les [outils en ligne](../outils/index.md) fonctionnent avec les deux lignées.
