# Premiers pas

Du premier allumage au premier équipement qui obéit, en une vingtaine de minutes,
jusqu'au tableau de bord.
Cette page va à l'essentiel ; chaque étape renvoie à sa page détaillée.

**Avant de commencer**, il vous faut :

* l'appareil, avec le firmware installé (voir l'[installateur web](../outils/installateur-web.md))
  ou un [boîtier officiel](materiel/boitiers-officiels.md) ;
* un téléphone ou un ordinateur avec le Wi-Fi ;
* le nom et le mot de passe de votre réseau Wi-Fi, ou un câble Ethernet branché à votre box ;
* une télécommande Somfy RTS qui pilote déjà l'équipement à ajouter.

## 1. Se connecter à l'appareil { #connexion }

Au tout premier démarrage, l'appareil n'est sur aucun réseau : il ouvre **son propre réseau
Wi-Fi**, le [point d'accès](../aide/point-d-acces.md).

1. Sur votre téléphone ou votre ordinateur, rejoignez le réseau Wi-Fi **ESPSomfyRTS**. Il est
   ouvert, sans mot de passe.
2. Ouvrez **`http://192.168.4.1`** dans un navigateur.

L'**assistant de connexion** s'affiche de lui-même : *Bienvenue !* La colonne de gauche rappelle que
vous êtes connecté directement à l'appareil.

![Assistant de connexion, ouvert sur le point d'accès](v3/img/premiers-pas-assistant){ .on-glb }

## 2. Le relier à votre réseau { #reseau }

L'assistant tient en trois étapes.

1. **Connexion** : choisissez `Wi-Fi` (*Le plus courant*), ou `Ethernet` si l'appareil est relié
   par câble.
2. **Réseau** : touchez votre réseau dans la liste, saisissez son mot de passe (*celui de votre
   box, souvent inscrit dessous*), et donnez si vous le voulez un nom à l'appareil. Puis
   `Enregistrer et connecter`.

    ![Assistant de connexion, réglages Wi-Fi](v3/img/assistant-connexion-wifi){ .on-glb }

3. **Terminé** : l'appareil rejoint votre réseau et son propre Wi-Fi disparaît, c'est normal.
   Notez l'adresse affichée, `http://<nom>.local`.

    ![Assistant de connexion, étape Terminé](v3/img/assistant-connexion-done){ .on-glb }

Reconnectez votre téléphone ou votre ordinateur à votre réseau habituel, puis ouvrez cette
adresse. Si elle ne répond pas, cherchez l'appareil dans la liste des appareils connectés de votre
box et ouvrez l'adresse IP qu'elle lui a donnée.

Pour aller plus loin : [Assistant de connexion](appareil/reseau/assistant-de-connexion.md).

## 3. La page d'accueil { #accueil }

Sur votre réseau, l'interface s'ouvre sur la **page d'accueil** : *Prêt à démarrer ? Suivez le
guide.* Ses quatre cartes sont les étapes de la mise en route ; la première, **Se connecter**, est
déjà **Fait**. Le gros bouton mène toujours à l'étape suivante.

![Page d'accueil, réseau fait](v3/img/premiers-pas-accueil-1){ .on-glb }

Pour aller plus loin : [Page d'accueil](accueil.md).

### Régler vos préférences { #preferences }

`Régler vos préférences` ouvre **Préférences**, onglet **Langue & région**. Deux réglages suffisent
pour commencer :

* **Fuseau horaire** : celui de votre région, dont dépend l'heure des plannings ;
* **Position géographique** : latitude et longitude de votre domicile, pour les plannings au lever
  ou au coucher du soleil. Le plus simple : `Localisation via assistant GitHub`, puis votre ville.

Puis `Enregistrer`. La langue, le thème et la couleur se règlent aussi ici, quand vous voulez.

![Préférences, onglet Langue & région](v3/img/preferences-region){ .on-glb }

Pour aller plus loin : [Préférences](appareil/preferences/index.md#region).

### Régler la radio { #radio }

`Configurer la radio` ouvre **Radio**.

!!! tip "Boîtier officiel : rien à régler ici"

    Sur un [boîtier officiel](materiel/boitiers-officiels.md), les broches de la radio sont déjà
    assignées et la radio est déjà activée : passez directement au
    [test de vos télécommandes](#test-telecommandes).

Sur un montage maison, la radio est **désactivée** au premier démarrage, le temps de vérifier le
câblage.

1. Onglet **Matériel** : choisissez le **Modèle de carte**. Une carte connue remplit les broches
   toute seule.
2. **Vérifiez que ces broches correspondent à votre câblage** du module CC1101 : SCK, CSN, MOSI,
   MISO, TX et RX. Le brochage de chaque carte est décrit dans
   [Configuration des broches](../commun/composants.md#configuration-des-broches-pins). Une
   broche fausse empêche la radio de démarrer.
3. Dans le bandeau, **Module radio** : `Oui`, puis `Enregistrer`. Le bandeau affiche *La radio
   est activée*. Si elle reste désactivée, voir le [dépannage radio](appareil/radio/depannage.md).

![Radio, onglet Matériel, radio encore désactivée](v3/img/premiers-pas-radio){ .on-glb }

Pour aller plus loin : [Radio](appareil/radio/index.md#hardware).

### Vos télécommandes sont-elles reconnues ? { #test-telecommandes }

Une télécommande peut émettre un peu à côté de la fréquence d'usine. Avant de régler quoi que ce
soit, vérifiez si l'appareil entend bien les vôtres.

1. Onglet **Réception**, tuile **Assistant de réception** : `Tester mes télécommandes physiques`.
2. Munissez-vous de toutes vos télécommandes, puis `Commencer`.
3. Pour chacune, un **bref appui** sur n'importe quel bouton, près de l'appareil. L'assistant dit
   si elle est reconnue, avec son ID et son signal, puis demande s'il y en a une autre.

![Test des télécommandes : une télécommande reconnue, une autre hors de la fenêtre d'écoute](v3/img/radio-fen-test-2){ .on-glb }

À la fin, la tuile résume le résultat :

* *Toutes vos télécommandes sont reconnues* — *Aucun réglage nécessaire.* : il n'y a rien à
  configurer côté fréquences, passez à la suite ;
* *Des télécommandes demandent un ajustement* : l'assistant a mesuré leur fréquence et propose un
  réglage ; `Voir les réglages proposés`, puis acceptez-le.

![Radio, onglet Réception : toutes les télécommandes sont reconnues](v3/img/premiers-pas-reception){ .on-glb }

Pour aller plus loin : [Test des télécommandes](appareil/radio/assistant-de-reglages.md).

## 4. Ajouter votre premier équipement { #equipement }

De retour sur l'accueil, les trois premières cartes sont faites : `Ajouter mon premier
équipement` ouvre l'assistant.

![Page d'accueil, prête pour le premier équipement](v3/img/premiers-pas-accueil-3){ .on-glb }

1. **Décrivez l'équipement** : choisissez son type (store enrouleur, store banne, porte de
   garage…), puis `Oui, écouter ma télécommande` et appuyez sur une touche de sa télécommande :
   *Télécommande reconnue*. Laissez cochée la case *L’associer à cet équipement, pour que ses
   appuis mettent à jour la position affichée* : la télécommande est alors **liée**. Donnez un nom
   à l'équipement et, si vous voulez, une pièce. `Créer l'équipement`.

    ![Assistant, page de création](v3/img/equipements-assistant-creer){ .on-glb }

    !!! tip "Pourquoi lier la télécommande"

        Un moteur RTS ne dit jamais où il en est : ESPSomfy-RTS calcule la position de
        l'équipement d'après les commandes qu'il envoie lui-même. Un appui sur une télécommande
        non liée lui échappe, et la position affichée devient fausse : sur le tableau de bord,
        dans Home Assistant, et pour un planning qui vise un pourcentage. Liée, la télécommande
        est écoutée : à chaque appui, la position se met à jour. Elle continue de piloter
        l'équipement exactement comme avant.

2. **Appairage** : sur la télécommande, maintenez la touche **Prog** (souvent au dos) jusqu'à ce
   que l'équipement fasse un bref va-et-vient, puis `Il a fait un va-et-vient`. Maintenez ensuite
   le bouton **Prog** de l'écran environ une seconde : l'équipement refait un va-et-vient. Il
   reconnaît désormais ESPSomfy-RTS.

    ![Assistant, étape Appairage](v3/img/equipements-assistant-appairage){ .on-glb }

3. **Sens de rotation** : `▲ Monter`, puis dites ce qu'il a fait. `L'inverse` corrige le sens.
4. **Temps de course** : l'équipement complètement fermé, `Démarrer`, puis cliquez dès qu'il
   arrive en butée ; même chose dans l'autre sens. Ces temps permettent d'afficher sa position.
5. **Options** : répondez aux dernières questions (position favorite, capteur soleil…), puis
   `Terminer`.

Chaque étape est enregistrée dès qu'elle est finie : `Finir plus tard` ne fait rien perdre.

Pour aller plus loin : [Mise en service d'un équipement](habitation/equipements/mise-en-service.md),
[Appairage](habitation/equipements/appairage.md),
[Temps de course et lames](habitation/equipements/calibration.md),
[Télécommandes liées](habitation/equipements/liaison-telecommande.md).

## 5. Prendre en main { #prise-en-main }

### Tester votre équipement { #tester }

L'assistant fermé, l'équipement existe. Ouvrez sa fiche : page **Habitation**, puis un clic sur son
nom. Le bandeau de la fiche le dessine à sa position du moment et porte ses commandes : **Ouvrir**,
**My** et **Fermer** (ou **Actionner** pour une porte de garage ou un portail à une touche).

Appuyez sur **Ouvrir** ou **Fermer** et regardez l'équipement : **s'il bouge, c'est gagné.** Le
dessin suit le mouvement.

![Fiche de l'équipement, avec ses commandes dans le bandeau](v3/img/premiers-pas-fiche){ .on-glb }

S'il ne bouge pas : refaites l'[appairage](habitation/equipements/appairage.md) depuis l'onglet
**Réglages** de la fiche, ligne **Appairage** ; s'il part dans le mauvais sens, la ligne **Sens de
rotation** l'inverse. Voir aussi le [dépannage radio](appareil/radio/depannage.md).

Pour aller plus loin : [La fiche d'un équipement](habitation/equipements/fiche-equipement.md).

### La page Habitation { #habitation }

La page **Habitation**, dans le menu, rassemble tout ce que pilote l'appareil. Votre premier
équipement y attend sous **Pas encore rangés**.

![Page Habitation, le premier équipement pas encore rangé](v3/img/premiers-pas-habitation){ .on-glb }

* En tête, les blocs `Ajouter Pièce`, `Ajouter Groupe` et `Ajouter équipement` créent une pièce, un
  groupe ou un autre équipement.
* Créer vos pièces est facultatif ; le tableau de bord regroupera alors vos équipements pièce par
  pièce.
* Un clic sur un élément ouvre sa fiche.

Pour aller plus loin : [Habitation](habitation/index.md).

### Le tableau de bord { #tableau-de-bord }

Dès le premier équipement créé, le **tableau de bord** remplace la page d'accueil. C'est là que
vous piloterez au quotidien : chaque équipement a sa carte, avec son dessin, son état et ses
commandes, et l'en-tête commande toute la maison d'un geste.

![Tableau de bord avec le premier équipement](v3/img/premiers-pas-tableau-de-bord){ .on-glb }

Pour aller plus loin : [Tableau de bord](tableau-de-bord/index.md).


## Et ensuite { #ensuite }

Votre installation tourne. Selon vos envies :

| Envie | Où |
|---|---|
| Ranger vos équipements par pièce, en ajouter d'autres | [Habitation](habitation/index.md) |
| Commander plusieurs équipements d'un seul geste | [Groupes](habitation/groupes/index.md) |
| Ouvrir au lever du soleil, fermer le soir | [Plannings](habitation/plannings.md) |
| Piloter depuis Home Assistant | [Home Assistant](domotique/home-assistant/index.md) |
