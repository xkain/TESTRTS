# Scènes

Une **scène** place plusieurs équipements, chacun à sa propre position, d'une seule commande :
*Matin*, *Cinéma*, *Nuit*. On la lance depuis sa fiche, le [tableau de bord](../tableau-de-bord/index.md#scenes),
un [planning](plannings.md) ou un système domotique. La page **Scènes** les liste ; un clic sur
une scène ouvre sa fiche, qui se lit en trois onglets.

On y arrive par l'entrée **Scènes** de la barre latérale, qui rappelle leur nombre (*2 scène(s)*),
par la tuile **Scènes** des Réglages, ou par le crayon de la tuile **Scènes** du panneau
[Créer et gérer](../tableau-de-bord/index.md#creer-gerer).

## Ce que fait une scène { #principe }

Une scène est une liste d'équipements, chacun avec sa consigne. La lancer met ces commandes dans
la file d'émission de l'appareil, **l'une après l'autre**, dans l'ordre de la liste, avec le
**délai entre commandes** réglé dans [Radio](../appareil/radio/index.md). Les équipements absents
de la liste ne bougent pas.

| Consigne | Commande envoyée |
|---|---|
| **Position** | l'équipement rejoint le pourcentage réglé, et l'inclinaison réglée s'il a des lames |
| **My** | la vraie commande **My** : le moteur rejoint sa position favorite, telle qu'il l'a mémorisée au moment du lancement |
| **Inclinaison** seule | pour un équipement de type d'inclinaison **Inclinaison seule** : les lames rejoignent l'inclinaison réglée |

| Point | Comportement |
|---|---|
| **Pendant la scène** | un arrêt envoyé à l'un de ses équipements le stoppe, et la scène ne lui envoie plus rien ; la suite continue pour les autres |
| **Équipement supprimé** | il est retiré des scènes qui le contenaient ; la scène reste |
| **Pièce supprimée** | une scène rangée dans cette pièce passe dans **Toute la maison** |
| **Retour du moteur** | aucun : comme toute commande RTS, la scène part sans accusé de réception. Les positions affichées sont celles que l'appareil calcule |

Une scène ne contient que des équipements, pas de groupe : pour qu'un groupe en fasse partie,
ajoutez ses équipements un à un, chacun avec sa position.

**14 scènes** au plus.

## La page Scènes { #liste }

![Page Scènes](v3/img/scenes-page){ .on-glb }

### Le bandeau

Le bandeau est à gauche sur ordinateur, en haut de la page sur tablette et téléphone (sous
1000 px).

| Élément | Contenu |
|---|---|
| **Titre** | **Scènes** |
| **Description** | *Une scène place plusieurs équipements, chacun à sa propre position, d'une seule commande.* |
| **Jauge** | les scènes créées, *n sur 14*, et les places libres, avec une barre de remplissage |

Sur tablette, la description est masquée. Sur téléphone (sous 768 px), la jauge se réduit à
*n sur 14*, et les outils passent derrière le bouton ⋮ (`Rechercher et trier`) du bandeau.

### Rechercher et trier { #outils }

| Outil | Effet |
|---|---|
| **Recherche** (*Rechercher une scène, un équipement…*) | garde les scènes dont le nom, la pièce ou le nom d'un équipement contient le texte tapé |
| **Trier** `A → Z` | une seule liste, dans l'ordre alphabétique |
| **Trier** `Par pièce` | un intertitre par pièce (icône, nom, nombre de scènes), les pièces dans l'ordre alphabétique, **Toute la maison** en dernier |

### Liste vide

Sans aucune scène, la page affiche **Aucune scène pour l'instant** — *Créez « Matin », « Cinéma »
ou « Nuit » : chaque équipement de la scène va à la position que vous lui donnez, d'un seul
geste.* — et la seule tuile d'ajout.

### Les tuiles { #tuiles }

En tête de liste, `Nouvelle scène` (*Plusieurs équipements, chacun à sa position*) ouvre la fiche
d'une scène vide. Une fois les 14 scènes créées, elle est grisée.

Une tuile par scène :

| Zone | Contenu |
|---|---|
| **Menu ⋮** (**Options**) | `Dupliquer` et `Supprimer` |
| **Nom** | le nom de la scène, puis sa pièce (ou **Toute la maison**) et *3 équipement(s)* |
| **Équipements** | les trois premiers, chacun avec l'icône de son type, son nom et sa consigne (*Fermé*, *40 %*, *My*, *inclinaison 30 %*) ; au-delà, *n autre(s)* |
| `Appliquer` | lance la scène, sans confirmation. Grisé tant que la scène n'a aucun équipement |

Un clic ailleurs sur la tuile ouvre la [fiche](#fiche).

| Commande du menu | Effet |
|---|---|
| `Dupliquer` | crée une copie, nommée d'après l'original suivi de *2*, avec les mêmes équipements et réglages, et ouvre sa fiche. Refusé quand les 14 scènes sont créées : *Limite maximale de scènes atteinte. Supprimez-en une avant d'en créer une nouvelle.* |
| `Supprimer` | demande **Supprimer « Sieste » ?** — *Cette action est définitive.* —, en ajoutant *1 horaire(s) qui le visent seront aussi supprimés.* si des plannings lancent la scène. Le bouton `Supprimer` supprime la scène et ces horaires ; les équipements ne sont pas touchés |

### Le lancement { #lancer }

Pendant l'envoi, le bouton qui a lancé la scène se remplit au fil des commandes et affiche
*Envoi k/n*, puis *Envoyée* une seconde et demie, avant de reprendre son libellé. Tous les
boutons de cette scène suivent la progression, sur cette page, sur sa fiche et au tableau de
bord, quel que soit l'endroit d'où elle est partie, plannings et domotique compris.

*Envoyée* veut dire que toutes les commandes sont parties, pas que les équipements sont arrivés.

## La fiche d'une scène { #fiche }

![Fiche d'une scène, onglet Équipements](v3/img/scenes-fiche){ .on-glb }

### Le bandeau

| Élément | Contenu |
|---|---|
| **Titre** | le nom de la scène, ou **Nouvelle scène** à la création |
| **Sous-titre** | la pièce et le nombre d'équipements : *Salon · 4 équipement(s)* ; à la création, *Choisissez les équipements, puis la position de chacun.* |
| `Appliquer la scène` | lance la scène telle qu'elle est **enregistrée** sur l'appareil (voir [Le lancement](#lancer)). Grisé à la création et tant que la liste est vide |
| **Pastille** | la pièce, ou **Toute la maison**. Masquée sur tablette et téléphone |

Le sous-titre et la pastille suivent la saisie, avant même l'enregistrement.

### Enregistrer { #enregistrer }

Rien ne s'applique tout de suite, pas même les équipements : dès qu'un réglage change, une barre
d'enregistrement apparaît, avec la liste des changements (*Nom : Matin → Réveil*,
*Équipements : 3 équipement(s) → 4 équipement(s)*, ou *→ positions modifiées* quand seules les
consignes ont changé), `Annuler` qui remet la scène enregistrée, et `Enregistrer`.

Le nom doit compter de 1 à 20 caractères, sinon : *Vous devez fournir un nom pour l'équipement
compris entre 1 et 20 caractères.* Un enregistrement réussi affiche *Ajouté avec succès* ou
*Enregistré avec succès*. Quitter la fiche avec des modifications en attente demande
confirmation.

À la création, l'onglet **Plannings** n'apparaît qu'après le premier enregistrement.

### Équipements { #devices }

La tuile **Ce que fait la scène** : *Seuls les équipements de la liste bougent, l'un après
l'autre. Les autres restent où ils sont.* Liste vide : *Aucun équipement pour l'instant.*

Chaque ligne montre l'icône du type de l'équipement, son nom, sa pièce et sa consigne. Un clic
sur la ligne la déplie :

| Réglage | Présent | Effet |
|---|---|---|
| `Position` / `My` | si le type de l'équipement a une position favorite, et s'il n'est pas en **Inclinaison seule** | choisit la consigne. Avec `My` : *L'équipement va à la position My enregistrée dans son moteur.* |
| **Position** | avec `Position` | un curseur de 0 à 100 %, dont la valeur et les bouts se lisent dans le vocabulaire de l'équipement (*Ouvert*, *Fermé*, un pourcentage) |
| **Inclinaison** | si l'équipement a des lames, sauf avec `My` | un curseur de 0 à 100 %. C'est le seul réglage d'un équipement en **Inclinaison seule** |
| `Retirer de la scène` | toujours | retire la ligne |

Sous la liste :

| Bouton | Effet |
|---|---|
| `Ajouter des équipements` | ouvre le panneau du même nom, décrit ci-dessous |
| `Reprendre leurs positions actuelles` | recopie dans chaque ligne la position et l'inclinaison actuelles de l'équipement ; une consigne `My` repasse en position. Grisé tant que la liste est vide |

Le panneau **Ajouter des équipements** (*Ils entrent dans la scène à leur position actuelle, à
régler ensuite.*) liste tous les équipements par pièce, **Sans pièce** en dernier, chacun avec son
état actuel. Ceux qui sont déjà dans la scène sont cochés et grisés (*Déjà dans la scène*).
`Ajouter (n)` les place en fin de liste ; `Annuler` ferme sans rien ajouter.

Les lignes sont envoyées dans l'ordre de la liste. Pour changer cet ordre, retirez une ligne puis
ajoutez l'équipement de nouveau : il revient en dernier.

La tuile **Bon à savoir** rappelle deux limites :

* *« Reprendre leurs positions actuelles » recopie les positions que l'appareil a calculées. La
  radio RTS ne renvoie rien : si un équipement a été bougé par une télécommande que l'appareil
  n'écoute pas, sa position peut être fausse.*
* *Les commandes partent l'une après l'autre, avec le délai entre commandes réglé dans Radio. Un
  arrêt envoyé pendant la scène stoppe l'équipement visé, la suite continue.*

### Général { #general }

| Tuile | Ce qu'elle montre ou permet |
|---|---|
| **Nom et pièce** | **Nom** (20 caractères au plus) et **Pièce**, ou **Sans pièce**. La pièce range la scène sur cette page et au tableau de bord ; elle ne limite pas les équipements de la scène, qui peuvent venir de toute la maison |
| **Comportement** | **Afficher sur le tableau de bord** (*Un bouton pour lancer la scène depuis le tableau de bord.*) et **Demander confirmation** (*Avant de lancer la scène depuis le tableau de bord.*), chacun `Oui` / `Non`. Une scène neuve est affichée, sans confirmation |
| **Home Assistant** | *Avec la découverte MQTT active, la scène apparaît dans Home Assistant comme une scène, à lancer depuis un tableau de bord ou une automatisation.* Voir [MQTT](../domotique/mqtt/topics.md#scenes) |

**Demander confirmation** ne vaut que pour le tableau de bord : la fiche, la tuile de la page
Scènes, les plannings et la domotique lancent la scène sans question.

### Plannings { #schedules }

Les programmations qui lancent cette scène, précédées de la tuile `Ajouter une programmation`.
La [fenêtre de programmation](plannings.md#programmation) s'y ouvre avec la scène pour cible,
sans pouvoir en changer. Voir [Une scène pour cible](plannings.md#scene).

## Pages liées

* [Tableau de bord](../tableau-de-bord/index.md#scenes)
* [Plannings](plannings.md)
* [Équipements](equipements/index.md)
* [Topics MQTT](../domotique/mqtt/topics.md#scenes)
