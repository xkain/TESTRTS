# Tableau de bord

Le **tableau de bord** est l'écran principal de l'interface. Il remplace la
[page d'accueil](../accueil.md) dès qu'un élément existe. Il montre vos groupes et vos équipements
sous forme de **cartes** : on les commande d'un geste, et un clic sur une carte ouvre sa
[fenêtre de commande](fiche-de-commande.md).

![Tableau de bord sur ordinateur, avec la colonne des pièces](v3/img/tableau-de-bord-pc){ .on-glb }

## Selon l'écran { #ecran }

La page se réorganise selon la largeur de l'écran :

| Écran | Pièces et maison | Groupes et équipements |
|---|---|---|
| **Ordinateur** (plus de 1000 px) | une **colonne** à gauche : le nom du logement et le bouton **+**, le résumé, les touches de toute la maison, les [scènes](#scenes) si elles sont dans la marge, la liste des pièces, puis `Personnaliser` et `Aide sur cette page` en bas | les blocs **Groupes**, **Équipements** et **Scènes**, l'un sous l'autre ou en colonnes |
| **Tablette** (768 à 1000 px) | en haut : le nom du logement, le résumé, le bouton **+**, le crayon (**Personnaliser**) et **?** (aide) sur une ligne, les touches `Ouvrir` / `Arrêter` / `Fermer` dessous, puis une rangée de puces de pièces | un **onglet** par bloc, avec son nombre de cartes ; toucher un onglet affiche aussitôt son bloc, on peut aussi glisser de l'un à l'autre |
| **Téléphone** (moins de 768 px) | les touches de toute la maison et le résumé passent dans l'**en-tête** de l'application ; il ne reste dans la page que la rangée de puces | les mêmes onglets ; `Aide sur cette page` en bas de la liste |

![Tableau de bord sur tablette](v3/img/tableau-de-bord-tablette){ .on-glb }

Sur téléphone, l'en-tête porte les trois touches de toute la maison, le résumé des ouvertures, un
menu **⋯** qui propose `Ajouter` (la fenêtre [Créer et gérer](#creer-gerer)) et `Personnaliser`, et
le bouton **Menu**, qui ouvre la [barre latérale](../accueil.md).

![Tableau de bord sur téléphone](v3/img/tableau-de-bord-telephone){ .on-glb }

L'ordre des blocs, ceux qui s'affichent, leur disposition sur ordinateur (empilés, côte à côte,
en trois colonnes…) et sur mobile (onglets ou empilés) se règlent dans
[Personnaliser le tableau de bord](personnaliser.md#disposition).

## La maison et les pièces { #pieces }

### Toute la maison { #maison }

En tête de la colonne (ou de la page sur tablette) :

* le **nom du logement**, *Maison* tant qu'aucun nom n'est donné (il se règle dans
    [Personnaliser](personnaliser.md#affichage)) ;
* le **résumé**, par exemple *9/13 ouvert(s)*. Il ne compte que les volets, stores et rideaux :
    un portail, une porte de garage, un store banne ou un interrupteur n'y entrent pas ;
* les trois touches **Tout ouvrir**, **Tout arrêter** et **Tout fermer**, qui commandent ces mêmes
    équipements. **Tout arrêter** passe en couleur pendant un mouvement.

Le résumé et ces touches disparaissent quand aucun équipement ne s'y prête.

### Les pièces { #liste-pieces }

Sur ordinateur, la liste **Pièces** (avec leur nombre) commence par **Tout afficher**, puis une
ligne par pièce : son **nom**, son **nombre de cartes** (équipements et groupes rangés dans la
pièce) et son **état** (*Ouvert*, *Fermé*, un pourcentage pour un équipement seul, sinon
*n/m ouvert(s)*). Sur tablette et téléphone, les pièces sont des **puces** sur une rangée qui
défile, sans l'état.

Toucher une pièce **filtre** le tableau de bord : seules ses cartes restent, groupes compris.
**Tout afficher** rend toutes les cartes.

Sur ordinateur, la pièce choisie montre ses propres touches (ouvrir, arrêter, fermer) quand elle
contient au moins deux volets, stores ou rideaux.

Sur tablette et téléphone, le bouton au bout de la rangée (**Toutes les pièces**) ouvre un panneau :
**Tout afficher**, puis chaque pièce avec son résumé (*n/m ouvert(s)*, ou *n en mouvement*) et ses
touches, dès qu'elle contient un seul volet, store ou rideau. Toucher un nom choisit la pièce et
ferme le panneau.

Sans aucune pièce, la colonne se réduit à la maison et les équipements s'affichent à la suite.
Pour créer des pièces : [Pièces](../habitation/pieces.md).

## Créer et gérer { #creer-gerer }

Le bouton **+** (sur téléphone : `Ajouter` dans le menu **⋯** de l'en-tête) ouvre le panneau
**Créer et gérer** : *Touchez une tuile pour créer, le crayon pour ouvrir la liste.*

![Panneau Créer et gérer](v3/img/tableau-de-bord-creer-gerer){ .on-glb }

| Tuile | Toucher la tuile | Le crayon ouvre |
|---|---|---|
| **Équipements** | l'assistant [Ajouter un équipement](../habitation/equipements/creer.md) | la page [Habitation](../habitation/index.md), filtrée sur les équipements |
| **Groupes** | l'assistant [Créer un groupe](../habitation/groupes/creer.md) | la page Habitation, filtrée sur les groupes |
| **Pièces** | la fenêtre [Ajouter une pièce](../habitation/pieces.md#fenetre) | la page Habitation |
| **Scènes** | la fiche d'une [nouvelle scène](../habitation/scenes/creer.md) | la page [Scènes](../habitation/scenes/index.md) |
| **Plannings** | la fenêtre [Créer une programmation](../habitation/plannings/creer.md#programmation) | la page [Plannings](../habitation/plannings/index.md) |

Chaque tuile indique combien d'éléments existent sur le maximum (*16 sur 30*). Une tuile pleine
affiche *Plus de place* et ne crée plus rien ; son crayon ouvre toujours la liste.

## Les scènes { #scenes }

Une [scène](../habitation/scenes/index.md) apparaît au tableau de bord si elle a au moins un équipement
et que son option **Afficher sur le tableau de bord** est à `Oui`. Elles suivent l'ordre réglé dans
[Personnaliser](personnaliser.md#ordre), ou l'ordre alphabétique si le tri y est sur **A → Z**.

Elles prennent deux formes :

| Forme | Où | Toucher | Lancer |
|---|---|---|---|
| ![Pastille de scène](v3/img/tableau-de-bord-scene-pastille){ .on-glb width="110" }<br>**Pastille** : le nom et un bouton lecture | dans la marge de gauche sur ordinateur, au-dessus des pièces (réglage **Scènes dans la marge**) ; partout ailleurs si les scènes sont en **cartes compactes** | lance la scène ; un **appui long** ouvre sa fenêtre | d'un toucher |
| ![Carte de scène](v3/img/tableau-de-bord-scene-carte){ .on-glb width="260" }<br>**Carte** : le nom, *3 équipement(s)* et un grand bouton lecture | dans le bloc ou l'onglet **Scènes** | ouvre la [fenêtre de la scène](fiche-de-commande.md#scene) | par le bouton lecture seulement |

![Onglet Scènes du tableau de bord sur téléphone](v3/img/tableau-de-bord-scenes-telephone){ .on-glb width="390" }

Si l'option **Demander confirmation** de la scène est à `Oui`, le lancement demande d'abord
**Appliquer « Sieste » ?**, avec sa pièce et son nombre d'équipements, et `Appliquer la scène`.
Pendant l'envoi, le bouton se remplit au fil des commandes puis finit sur une coche (voir
[Le lancement](../habitation/scenes/index.md#lancer)).

## Les cartes d'équipement { #cartes-equipement }

Une carte montre le **dessin** de l'équipement à sa position réelle, une **pastille d'état**, le
**nom** (qui défile s'il est trop long) et ses **touches**. Toucher la carte en dehors des touches
ouvre sa [fenêtre de commande](fiche-de-commande.md).

La pastille indique *Ouvert*, *Fermé* ou un pourcentage ; pour un interrupteur, les mots choisis
dans sa fiche (*Marche* / *Arrêt*, par exemple). Pendant un mouvement, elle affiche
*Ouverture…* ou *Fermeture…* avec la position. Pour un store à lames, elle donne la position puis
l'inclinaison (*60 % | 40 %*). Un point s'y ajoute pendant un mouvement, et quand un portail ou une porte
de garage reste ouvert.

Les touches dépendent du type d'équipement :

| Carte | Touches |
|---|---|
| ![Carte d'un volet](v3/img/tableau-de-bord-carte-volet){ .on-glb width="200" } | **Volet** : monter, **my**, descendre. Pendant un mouvement, **my** devient un carré qui arrête l'équipement. |
| ![Carte d'un store enrouleur](v3/img/tableau-de-bord-carte-enrouleur){ .on-glb width="200" } | **Store enrouleur** : les mêmes touches. |
| ![Carte d'un rideau](v3/img/tableau-de-bord-carte-rideau){ .on-glb width="200" } | **Rideau** (gauche, centre ou droit) : les mêmes touches. |
| ![Carte d'un store vénitien](v3/img/tableau-de-bord-carte-venitien){ .on-glb width="200" } | **Store vénitien** : les mêmes, plus le bouton **⇅** sur le dessin, qui fait passer la carte en mode inclinaison (les flèches orientent alors les lames). Sans ce mode, un appui de deux secondes sur une flèche oriente aussi les lames. |
| ![Carte d'un store banne](v3/img/tableau-de-bord-carte-banne){ .on-glb width="200" } | **Store banne** : replier, **my**, déployer. |
| ![Carte d'un portail](v3/img/tableau-de-bord-carte-portail){ .on-glb width="200" } | **Portail** et **porte de garage 3 boutons** : ouvrir, **my** (qui l'arrête en mouvement), fermer. |
| ![Carte d'une porte de garage à un bouton](v3/img/tableau-de-bord-carte-garage){ .on-glb width="200" } | **Équipement à un bouton** (porte de garage 1 bouton, portail 1 bouton) : une seule touche, **Actionner**, qui enchaîne les mouvements. |
| ![Carte d'un interrupteur](v3/img/tableau-de-bord-carte-interrupteur){ .on-glb width="200" } | **Interrupteur 1 bouton** : une seule touche, **Actionner**. Un **interrupteur à deux boutons** a deux touches, **Marche** et **Arrêt**. |

Une carte **compacte** (réglage **Cartes compactes** de [Personnaliser](personnaliser.md#affichage))
garde les touches, mais réduit le dessin à une vignette à côté du nom, l'état et une barre de
position.

![Carte compacte d'un volet](v3/img/tableau-de-bord-carte-volet-compact){ .on-glb width="200" }

Quand l'équipement a un **capteur soleil**, un bouton soleil s'ajoute sur le dessin : il active ou
coupe le mode soleil. Une carte compacte n'en garde qu'un voyant, sans action. Les icônes soleil et vent de la pastille signalent ce que le capteur détecte.

!!! note "Confirmer avant d'envoyer"

    Si l'option **Confirmer avant d'envoyer** est activée dans la
    [fenêtre de commande](fiche-de-commande.md#options), chaque touche demande d'abord
    *Envoyer la commande à … ?*.

## Les cartes de groupe { #cartes-groupe }

![Carte d'un groupe](v3/img/tableau-de-bord-carte-groupe){ .on-glb width="380" }

Une carte de groupe montre le **nom**, le **résumé** de ses membres (*5/5 ouvert(s)*), les dessins
de ses quatre premiers membres (puis *+1*, *+8*… s'il y en a d'autres) et trois touches : monter,
**my**, descendre. Toucher la carte ouvre la [fenêtre de commande](fiche-de-commande.md#groupe) du
groupe, avec la liste de ses membres. Un groupe à capteur soleil a lui aussi son bouton soleil.

Avec les **cartes compactes** (voir [Personnaliser](personnaliser.md#affichage)), la carte tient sur
une ligne : les touches passent à côté du nom, et les dessins sont remplacés par une barre à un
segment par membre.

![Carte compacte d'un groupe](v3/img/tableau-de-bord-carte-groupe-compact){ .on-glb width="380" }

## Les rangements { #rangements }

La colonne **Groupes** porte son nombre de groupes. Dans la colonne **Équipements**, les cartes sont
rangées **par pièce** : *Sans pièce* en tête pour les équipements qui n'en ont pas, puis un titre
par pièce, avec son résumé. Ce rangement se coupe dans [Personnaliser](personnaliser.md#affichage). Les
groupes ne sont jamais rangés par pièce.

L'ordre des cartes se règle dans [Personnaliser](personnaliser.md#ordre).

## Quand quelque chose bouge { #mouvement }

* la carte en mouvement est soulignée (le **témoin de mouvement**, qui se coupe dans
    [Personnaliser](personnaliser.md#affichage)) ;
* l'en-tête de la colonne **Groupes** affiche *n en mouvement*, le nombre de groupes qui bougent
    (sauf si le témoin est coupé) : un clic fait défiler jusqu'à la carte ;
* une **notification** apparaît en bas : le nom et la position s'il n'y a qu'un équipement, sinon
    la liste, et un bouton `Voir` qui affiche la carte.

## Cartes masquées { #masquees }

Une carte se retire du tableau de bord par l'option **Afficher sur le tableau de bord** de la
[fiche de l'équipement](../habitation/equipements/modifier.md#general),
[du groupe](../habitation/groupes/modifier.md#general) ou
[de la scène](../habitation/scenes/modifier.md). Elle reste pilotable par les plannings et la
domotique. Le tableau de bord ne signale pas les cartes masquées : l'onglet
[Ordre](personnaliser.md#ordre) de Personnaliser les marque d'un œil barré.

Si toutes les cartes d'une sélection sont masquées, le tableau de bord le dit (*Toutes les cartes
sont masquées du tableau de bord.*) et propose `Personnaliser`.

## Pages liées

* [La fenêtre de commande](fiche-de-commande.md)
* [Personnaliser le tableau de bord](personnaliser.md)
* [Télécommande virtuelle](telecommande-virtuelle.md)
* [Habitation](../habitation/index.md)
* [Plannings](../habitation/plannings/index.md)
* [Scènes](../habitation/scenes/index.md)
