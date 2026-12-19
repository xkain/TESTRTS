---
title: Notice v2.x
---

# Notice des boîtiers officiels (v2.x)

## À qui s'adresse cette page ?

**Utilisateurs ciblés :** Cette page d'aide et l'utilitaire associé s'adressent **exclusivement** aux personnes ayant acheté l'un de [mes boîtiers préassemblés](https://www.leboncoin.fr/profile/77a39e2a-ddb5-44c8-828a-954652c46ee7). 

!!! note "Note"

    Les boîtiers étant exclusivement vendus en France, toutes les références à la vente du matériel et à l'utilitaire de préconfiguration ne sont visibles dans l'interface ESPSomfy-RTS que si celle-ci est configurée en **Français**. Si vous utilisez une autre langue, ces éléments n'apparaîtront pas afin de ne pas surcharger inutilement l'interface pour les personnes non concernées.

Les caractéristiques des deux éditions, leurs photos et le choix de l'alimentation sont
sur la page [Boîtiers officiels](index.md).

## 🛠️ L'Assistant de Configuration Automatique

### À quoi sert cet utilitaire ?
Par défaut, le firmware d'origine prévoit des réglages universels. Les boîtiers que je vous envoie sont **déjà entièrement préconfigurés et testés** avant expédition. Vous n'avez donc strictement rien à faire lors du premier branchement.

Cependant, cet utilitaire devient indispensable dans trois situations :

1. Après une mise à jour si, par hasard, certains paramètres système ont été réinitialisés.
2. Après un [Factory Reset](../v2/maintenance/factory-reset.md) (remise à zéro totale) de votre boîtier.
3. Après la restauration d'une sauvegarde sur un boîtier remis à zéro : le fichier de sauvegarde ne contient pas le modèle de boîtier mémorisé par l'assistant.

Dans le cas d'un Factory Reset complet, votre matériel repasse avec les configurations d'usine par défaut (interface en anglais, fuseau horaire Etc/UTC, broches GPIO de la radio non configurées). Repassez d'abord l'interface en **Français** : l'assistant n'apparaît que dans cette langue. Il règle ensuite le fuseau horaire Europe/Paris, injecte la configuration matérielle exacte de votre boîtier (assignation des GPIO pour le module CC1101) et active le module radio.

### Comment l'utiliser ?

1. Sélectionnez votre modèle de boîtier, **Wi-Fi** ou **Ethernet & Wi-Fi**. Aucun n'est choisi d'avance, et le bouton `DÉMARRER` reste grisé tant que vous n'avez pas fait votre choix.
2. Cliquez sur `DÉMARRER`, puis confirmez avec `OUI`.
3. Chaque étape n'est cochée qu'une fois enregistrée par votre boîtier. Quand les trois sont cochées, la page se recharge d'elle-même : ESPSomfy-RTS est préconfiguré pour votre boîtier.

Si un enregistrement échoue, l'assistant reste ouvert, n'affiche cochées que les étapes réussies et vous propose `RÉESSAYER`.


<img class="on-glb" width="800px" alt="Capture d&#39;écran_20260528_112324" src="../v2/img/boitiers-preassembles-3-clair.webp#only-light" /><img class="on-glb" width="800px" alt="Capture d&#39;écran_20260528_112324" src="../v2/img/boitiers-preassembles-3-sombre.webp#only-dark" />

### Ce qui change ensuite dans l'interface

L'assistant mémorise le modèle choisi. L'interface s'adapte alors à votre boîtier pour vous éviter les réglages délicats :

| Où | Édition Wi-Fi | Édition Ethernet & Wi-Fi |
|---|---|---|
| **Radio** | Le choix des GPIO est remplacé par l'étiquette **GPIO préconfigurées** | Le choix des GPIO est remplacé par l'étiquette **GPIO préconfigurées** |
| **Réseau › Connexion** | Le choix **Ethernet** n'est plus proposé (ce boîtier n'a pas de prise Ethernet) | Le type de carte et le secours Wi-Fi sont remplacés par une tuile de configuration automatique, voir [ci-dessous](#ethernet-wifi) |

!!! tip "Astuce"

    Pour retrouver le réglage manuel, cliquez **5 fois rapidement** sur l'étiquette **GPIO préconfigurées** (page Radio) ou sur le titre de la tuile **Édition Ethernet & Wi-Fi** (page Réseau). Il réapparaît jusqu'au prochain rechargement de la page.

## Où trouver l'assistant ?

L'utilitaire se lance depuis l'onglet **Options** de la page **Système**, avec le bouton **Boîtier acheté en ligne**. Il y reste disponible à tout moment, même une fois votre tableau de bord configuré.

<img class="on-glb" width="800" src="../v2/img/boitiers-preassembles-5-clair.webp#only-light" /><img class="on-glb" width="800" src="../v2/img/boitiers-preassembles-5-sombre.webp#only-dark" />

### Spécificités pour les boîtiers Ethernet & Wi-Fi { #ethernet-wifi }

Votre boîtier fonctionne d'abord en Wi-Fi. Le passage en Ethernet se fait en quelques clics, une fois l'assistant lancé :

1. **Configurez d'abord votre Wi-Fi.** C'est lui qui prend le relais si le câble Ethernet est débranché. Tant qu'aucun réseau Wi-Fi n'est enregistré, la tuile Ethernet reste grisée et vous propose `CONFIGURER LE WI-FI`.
2. **Branchez le câble Ethernet**, puis dans **Réseau › Connexion**, choisissez **Ethernet**.
3. **Cliquez sur `CONFIGURER L'ETHERNET AUTOMATIQUEMENT`** dans la tuile **Édition Ethernet & Wi-Fi**. Elle choisit pour vous la carte **WT32-ETH01** et active le **secours Wi-Fi**. Vous n'avez rien d'autre à régler.

    <img class="on-glb" width="800" src="../v2/img/boitiers-preassembles-6-clair.webp#only-light" /><img class="on-glb" width="800" src="../v2/img/boitiers-preassembles-6-sombre.webp#only-dark" />

4. **Cliquez sur `ENREGISTRER`.** Sur ce boîtier, vous n'avez **ni type de carte à choisir, ni case à cocher pour confirmer les réglages** : la tuile a déjà fait les deux. Une fenêtre **Passer en Ethernet** s'ouvre à la place et résume la suite en trois étapes : brancher le câble, l'adresse IP qui va changer, puis comment retrouver l'interface. Confirmez avec `PASSER EN ETHERNET`.

    <img class="on-glb" width="600" src="../v2/img/boitiers-preassembles-7-clair.webp#only-light" /><img class="on-glb" width="600" src="../v2/img/boitiers-preassembles-7-sombre.webp#only-dark" />

!!! important "Votre boîtier change d'adresse"

    Il redémarre sur l'Ethernet, et la connexion Ethernet n'est pas la même que la connexion Wi-Fi : votre box internet lui attribue une **autre adresse IP**. La page ouverte ne répondra plus. Le passage peut prendre un peu de temps : patientez un moment, puis rechargez la page si vous étiez sur **http://espsomfyrts.local** (ou le nom d'hôte que vous avez choisi), ou ouvrez cette adresse. Si cette adresse ne s'ouvre pas, cherchez **ESPSomfyRTS** dans la liste des appareils connectés de votre box internet : elle indique la nouvelle adresse IP.

!!! note "Note"

    Si le câble Ethernet est débranché, le boîtier repasse tout seul sur votre Wi-Fi après un court délai, et redevient joignable à son adresse Wi-Fi.

!!! warning "Ne changez pas le type de carte à la main"

    La tuile sélectionne d'office le bon modèle. Choisir un autre type de carte appliquerait une mauvaise assignation des broches (GPIO). En raison des conflits électriques que cela peut engendrer sur les lignes de communication de la puce réseau, **un mauvais paramétrage peut rendre l'interface inaccessible, voire endommager le matériel de façon permanente.**

## 🔎 Lire le moniteur série { #serial-monitor }

Le moniteur série affiche ce que fait votre boîtier en direct : utile pour un diagnostic, ou si on vous le demande en cas de problème. La page [Journaux du port série](../tools/serial-logs.md) explique pas à pas comment le lire depuis votre navigateur, sans rien installer, avec [web.esphome.io](https://web.esphome.io).

!!! important "Édition Ethernet & Wi-Fi"

    **Le journal reste vide tant que vous n'avez pas cliqué sur `Réinitialiser l'appareil`** dans la fenêtre des journaux. Ce n'est pas une panne : le module USB intégré est relié à la ligne de redémarrage du boîtier. Ce bouton le relance, puis le journal défile, démarrage compris.

    Le boîtier redémarre donc : il quitte le réseau quelques secondes, puis revient. Les autres terminaux série (moniteur de l'IDE Arduino, `screen`, `minicom`…) le font aussi redémarrer dès l'ouverture du port.

---

## Merci pour votre confiance !

Merci d'avoir choisi l'un de ces boîtiers. Votre achat contribue directement au temps que je consacre au développement et au maintien de ce projet.
