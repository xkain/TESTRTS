---
title: Notice v3.x
---

# Notice des boîtiers officiels (v3.x)

## À qui s'adresse cette page ?

**Utilisateurs ciblés :** Cette page d'aide s'adresse **exclusivement** aux personnes ayant acheté l'un de [mes boîtiers officiels](https://www.leboncoin.fr/profile/77a39e2a-ddb5-44c8-828a-954652c46ee7) pré-assemblés.

Les caractéristiques des deux éditions, leurs photos et le choix de l'alimentation sont
sur la page [Boîtiers officiels](index.md). Votre boîtier arrive préconfiguré et testé :
au premier démarrage, il ne reste que le réseau, puis la
[configuration de vos équipements](../v3/home/devices/index.md).

## Mise en service

### Connexion réseau pour l'édition Ethernet & Wi-Fi

Au premier démarrage, l'assistant de connexion propose un choix entre deux modes : **Wi-Fi**, ou **Ethernet + Wi-Fi de secours**.

Le dernier est recommandé : en cas de déconnexion ou de problème sur le câble Ethernet, le boîtier bascule automatiquement après un certain temps sur votre réseau Wi-Fi pour garantir la continuité du service. En le choisissant, l'assistant vous demande directement vos identifiants Wi-Fi.

### Radio et carte réseau : câblées d'usine

La radio de votre boîtier, et la carte réseau de l'édition Ethernet & Wi-Fi, sont câblées
d'usine. Il n'y a rien à y régler : l'onglet **Matériel** de la page
[Radio](../v3/controller/radio/index.md#hardware) et l'onglet **Ethernet** de la page
[Réseau](../v3/controller/network/index.md#ethernet) n'apparaissent donc pas.

!!! warning "Vous n'avez pas besoin d'y toucher"

    Cinq clics sur l'icône du bandeau de la page font apparaître l'onglet, pour un dépannage,
    jusqu'au prochain rechargement de la page. Tout y est déjà câblé d'usine : n'y modifiez rien,
    sauf si on vous le demande en cas de problème.

![Radio, onglet Matériel d'un boîtier officiel](v3/img/notice-radio-hardware){ .on-glb }

### Câblage d'usine { #wiring }

Pour information, voici les broches (GPIO) de l'ESP32 câblées dans chaque édition. Le firmware
de votre boîtier les connaît déjà : ce tableau ne sert qu'à comprendre ce que montre l'onglet
**Matériel**.

| Module radio (CC1101) | Rôle | Édition Wi-Fi<br>ESP32 D1 Mini | Édition Ethernet & Wi-Fi<br>WT32-ETH01 |
|---|---|---|---|
| **SCK** | horloge de la liaison SPI | GPIO18 | GPIO14 |
| **MOSI** | données de l'ESP32 vers le module | GPIO23 | GPIO15 |
| **MISO** | données du module vers l'ESP32 | GPIO19 | GPIO4 |
| **CSN** | sélection du module | GPIO5 | GPIO12 |
| **TX** (GDO0) | émission | GPIO21 | GPIO2 |
| **RX** (GDO2) | réception | GPIO22 | GPIO35 |
| **Voyant d'état** | | GPIO2, bleu | GPIO5, vert |

La carte réseau de l'édition Ethernet & Wi-Fi est celle du WT32-ETH01 :

| Réglage | Valeur |
|---|---|
| **Type de puce PHY** | LAN8720 |
| **Adresse PHY** | 1 |
| **Mode d’horloge** | GPIO0 IN |
| **Broche d’alimentation** | GPIO16 |
| **Broche MDC** | GPIO23 |
| **Broche MDIO** | GPIO18 |

### En cas de besoin de remise à zéro

Le boîtier dispose d'un [firmware de secours](../v3/controller/system/rescue-firmware.md) : trois
coupures d'alimentation volontaires y mènent, avec un réseau de réparation indépendant, où
vous choisissez précisément quoi réinitialiser (réseau, sécurité, équipements, jusqu'à la
réinitialisation d'usine complète) — rien n'est effacé sans confirmation. Même
dans ce dernier cas, vos réglages régionaux (langue, fuseau horaire) et l'assignation des
GPIO radio reviennent automatiquement aux bonnes valeurs : le firmware de ces boîtiers les
embarque déjà comme réglages par défaut, il n'y a rien à ressaisir.

Avant toute réinitialisation d'usine complète, pensez à faire une
[sauvegarde](../tools/web-installer.md#back-up-first) pour pouvoir restaurer votre
configuration ensuite.

## Lire le moniteur série { #serial-monitor }

Le moniteur série affiche ce que fait votre boîtier en direct : utile pour un diagnostic, ou si on vous le demande en cas de problème. La page [Journaux du port série](../tools/serial-logs.md) explique pas à pas comment le lire depuis votre navigateur, sans rien installer, avec [web.esphome.io](https://web.esphome.io).

!!! important "Édition Ethernet & Wi-Fi"

    **Le journal reste vide tant que vous n'avez pas cliqué sur `Réinitialiser l'appareil`** dans la fenêtre des journaux. Ce n'est pas une panne : le module USB intégré est relié à la ligne de redémarrage du boîtier. Ce bouton le relance, puis le journal défile, démarrage compris.

    Le boîtier redémarre donc : il quitte le réseau quelques secondes, puis revient. Les autres terminaux série (moniteur de l'IDE Arduino, `screen`, `minicom`…) le font aussi redémarrer dès l'ouverture du port.

---

## Un grand merci pour votre soutien !

Avant toute chose, je tenais à vous remercier d'avoir acheté l'un de mes boîtiers officiels. En faisant ce choix, **vous soutenez directement mon travail de développement**.

C'est grâce à votre confiance et à votre contribution que je peux passer du temps à faire avancer ce projet. **Merci à vous !**

