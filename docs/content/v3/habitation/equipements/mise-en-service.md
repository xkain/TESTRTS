# Mise en service d'un équipement

L'assistant **Ajouter un équipement** crée l'équipement, puis le met en service : appairage, sens,
temps de course, position favorite. Il pose des questions simples, une étape à la fois, et
**enregistre chaque étape dès qu'elle est finie** : quitter en route ne fait rien perdre.

Il s'ouvre, sur la page [Habitation](../index.md), par le bloc `Ajouter équipement` en tête de la
liste ou par la ligne `Ajouter ici` d'une pièce, qu'il choisit alors d'avance. Il s'ouvre aussi par
la tuile **Équipements** du panneau [Créer et gérer](../../tableau-de-bord/index.md#creer-gerer) du
tableau de bord, ou depuis la [page d'accueil](../../accueil.md).

![Assistant Ajouter un équipement, page de création](v3/img/equipements-assistant-creer){ .on-glb }

## La fenêtre

| Zone | Contenu |
|---|---|
| **Colonne** | à gauche sur ordinateur, en bandeau sur tablette et téléphone : le titre **Ajouter un équipement**, le nom et le type de l'équipement, puis les étapes : **Créer l'équipement**, et sous **Mettre en service**, celles que son type demande |
| **Menu ⋮** de la colonne | `Mode guidé` (*Étape par étape*) ou `Mode expert` (*Les commandes seules, sans étapes*), à la création et à l'appairage. Voir [Mode expert](#mode-expert) |
| **Pied** | `Retour`, une indication de ce qui manque, `Passer cette étape`, `Annuler` (puis `Finir plus tard` une fois l'équipement créé) et le bouton principal |

La liste des étapes suit le type dès qu'il est choisi : un store vénitien à moteur unique y fait
paraître les étapes des lames avant même la création. Une étape faite ou passée se rouvre d'un clic
dans la colonne. Sur téléphone, la colonne ne montre que l'étape précédente, la courante et la
suivante, avec une barre pour l'ensemble et *Étape 2 sur 6 · Appairage*.

## Décrire l'équipement { #creer }

La première page, **Décrivez l'équipement**, tient en trois sections. Les deux dernières restent
grisées tant que le type n'est pas complet : le nom proposé et la suite en dépendent.

### 1. Quel type d'équipement ? { #type }

Une grille de familles, chacune dessinée comme sur le tableau de bord, puis, pour certaines, une
ou plusieurs questions :

| Famille | Ce que l'assistant demande |
|---|---|
| **Volet**, **Store enrouleur**, **Store banne** | rien de plus |
| **Store vénitien** | **Comment ses lames s'orientent-elles ?** Voir ci-dessous |
| **Rideau** | **De quel côté s'ouvre-t-il ?** `Vers la gauche`, `Par le centre`, `Vers la droite` |
| **Porte de garage** | **Combien de touches sur sa télécommande ?** `3 touches (monter, stop, descendre)` ou `1 seule touche` |
| **Portail** | **Comment s'ouvre-t-il ?** `Un vantail, à gauche`, `Deux vantaux`, `Un vantail, à droite`, puis le nombre de touches |
| **Interrupteur** | **Combien de touches ?** `2 touches (marche / arrêt)` ou `1 touche (bascule)` ; **Que commande-t-il ?** `Une lumière`, `Un appareil`, `Un ouvrant`, `Autre chose`, qui choisit les mots de l'état (*Son état s'affichera « Allumé » ou « Éteint ».*) ; **Comment le contact réagit-il ?** |

**Pour un store vénitien**, il n'y a pas de réponse par défaut : un mauvais type d'orientation
fausserait toute la mesure.

| Réponse | Signification |
|---|---|
| `Moteur unique (intégré)` | le même moteur oriente les lames puis déplace l'équipement, ou l'inverse ; l'assistant demandera dans quel ordre |
| `Moteur d'orientation séparé` | un second moteur oriente les lames ; course et orientation sont mesurées séparément |
| `Mode Euro` | course et orientation gérées ensemble par le même moteur, sans ordre à détecter |
| `Orientation seule` | pas de course : seule l'orientation des lames est mesurée |
| `Course uniquement` | l'équipement n'oriente pas ses lames |

**Pour un interrupteur**, le contact peut rester dans l'état (`Il reste dans l'état` : *Le contact
reste fermé jusqu'à la commande suivante (bistable).*) ou donner une impulsion (`Il donne une
impulsion` : *Le contact se ferme brièvement puis se rouvre, comme un bouton poussoir.*), avec une
**Durée de l'impulsion (ms)**, 200 par défaut. Voir
[Contrôle des moteurs avec GPIO](../../materiel/controle-moteurs-gpio.md) pour le câblage.

### Copier un équipement existant { #copier }

Sous la grille, **Ou copier un équipement existant** : *Type, protocole, sens, temps de course et
options sont repris ; nom, pièce, ID, télécommandes et position My ne le sont pas.* Le choix d'un
équipement demande **Créer une copie de « nom » ?** ; `Créer` crée la copie tout de suite, sous un
nom tiré du type (*Volet 3*), et ouvre sa fiche. L'appairage et la position favorite restent à
faire.

### 2. Avez-vous déjà une télécommande physique pour cet équipement ? { #telecommande }

![Télécommande reconnue, puis le nom et la pièce](v3/img/equipements-assistant-creer-2){ .on-glb }

*Appuyez sur une de ses touches : l'appareil reconnaît tout seul le protocole, et la télécommande
reste utilisable.*

| Choix ou résultat | Ce qui se passe |
|---|---|
| `Oui, écouter ma télécommande` | **En écoute…** pendant 30 secondes : *Appuyez brièvement sur n'importe quelle touche de la télécommande de cet équipement, près de l'appareil.* |
| **Télécommande reconnue** | *Le protocole a été réglé d'après elle.* Le protocole, la longueur de trame, l'adresse et le signal s'affichent |
| **Cette télécommande pilote déjà « nom »** | *Elle peut piloter plusieurs équipements à la fois. Le protocole a quand même été repris.* |
| **Aucune télécommande entendue** | *Vérifiez sa pile ou rapprochez-vous de l'appareil, puis réessayez.* `Réessayer`, ou continuer sans |
| `Non, je n'en ai pas` | *Les réglages par défaut conviennent à la plupart des moteurs Somfy RTS. Il faudra quand même une télécommande déjà appairée pour ouvrir la mémoire du moteur au moment de l'appairage.* |

Une fois la télécommande entendue, une case, cochée par défaut, propose de **l'associer à cet
équipement, pour que ses appuis mettent à jour la position affichée** : elle sera liée dès la
création (voir [Télécommandes liées](liaison-telecommande.md)).

Dessous, **À quoi ressemble-t-elle ?** — *Facultatif. La télécommande virtuelle de l'équipement
prendra son allure et ses touches.* — propose trois modèles qui conviennent au type, puis `Autres
modèles` (voir [Choisir la télécommande](../../tableau-de-bord/telecommande-virtuelle.md#choisir)).
`Écouter une autre télécommande` recommence l'écoute.

**Options avancées** (*— protocole RTS, 56 bits, ID 123456*) : **Protocole** (`RTS`, `RTW`,
`RTV`), **Bit** et **ID Équipement**, marqués *détecté* quand une télécommande les a donnés. *Les
valeurs par défaut conviennent à la grande majorité des moteurs Somfy RTS. Ne changez l'ID que pour
reprendre celui d'un ancien appareil.*

### 3. Quel nom lui donner ? { #nom }

Le **Nom** (20 caractères au plus) est *proposé d'après le type : changez-le librement. C'est le
nom affiché sur le tableau de bord et dans votre système domotique.* La **Pièce** se choisit dans la liste ;
`Ajouter Pièce` en crée une sans quitter l'assistant.

*« Créer l'équipement » l'enregistre tout de suite : il apparaît dans la liste, et la mise en
service commence ici même. Vous pourrez vous arrêter à tout moment.* `Créer l'équipement` reste
grisé tant qu'il manque le type, une réponse ou le nom, ou pendant l'écoute.

## Mettre en service { #taches }

![Assistant, étape Appairage](v3/img/equipements-assistant-appairage){ .on-glb }

L'équipement est créé (*« nom » est créé. La suite s'enregistre au fur et à mesure.*). L'assistant
enchaîne les étapes que son type demande :

| Étape | Quand | Page |
|---|---|---|
| **Appairage** (**Appairage du moteur**, ou **du récepteur** pour un interrupteur) | sauf pour un relais (`IO-Relay`, `IO_Remote`), qui n'a pas de radio | [Appairage](appairage.md) |
| **Sens de rotation** (**Sens des lames** pour un store à orientation seule, **Test de commande** pour un type à une touche ou un interrupteur) | toujours | [Sens de rotation](appairage.md#sens-de-rotation) |
| **Temps de course** | équipement qui a une course | [Temps de course](calibration.md) |
| **Orientation des lames** | store vénitien qui oriente ses lames | [Orientation des lames](calibration.md#orientation-des-lames) |
| **Ordre lames / course** | store vénitien à moteur unique | [Ordre lames / course](calibration.md#ordre-lames-course) |
| **Options** | toujours | [Options](#options) |

Dans la colonne, chaque étape affiche sa description (*Il reconnaît ESPSomfy-RTS*, *Pour une
position juste*…), puis ce qu'elle a réglé une fois faite, ou *passée*. `Continuer` passe à la
suivante une fois l'étape faite ; `Passer cette étape` la met de côté.

Pour un équipement de type **Volet**, les étapes suivantes se présentent ainsi :

* **Sens de rotation** : on appuie sur `▲ Monter`, puis on dit ce qu'a fait l'équipement : `Rien`,
  `L'inverse` ou `Il est monté`. Voir [Sens de rotation](appairage.md#sens-de-rotation).

    ![Assistant, étape Sens de rotation](v3/img/equipements-assistant-etape-sens){ .on-glb }

* **Temps de course** : on chronomètre la montée, puis la descente, et chaque temps s'ajuste de
  ± 0,1 s avant `Suivant`. Voir [Temps de course](calibration.md).

    ![Assistant, étape Temps de course, les deux sens mesurés](v3/img/equipements-assistant-etape-course){ .on-glb }

* **Options** : les dernières questions, décrites [ci-dessous](#options).

### Reprendre plus tard { #reprendre }

`Finir plus tard` ferme l'assistant : tout ce qui est fait est déjà enregistré. Un équipement dont
la mise en service n'est pas finie se repère :

* sur la page [Habitation](../index.md), par *Mise en service à finir* et un point orange sur sa
  ligne, *n à finir* sur sa pièce, et le filtre `Mise en service à finir` ;
* sur le [tableau de bord](../../tableau-de-bord/index.md), dans l'onglet
  [Options](../../tableau-de-bord/fiche-de-commande.md#options) de sa fenêtre de commande, à la
  ligne **Réglages** (*n étapes à finir*), qui rouvre l'assistant (titré **Mise en service**) sur
  les étapes restantes ;
* dans l'onglet [Réglages](fiche-equipement.md#mise-en-service) de sa fiche, où
  `Reprendre avec l'assistant` relance l'assistant et où chaque étape se refait seule d'un clic.

## Options { #options }

![Assistant, étape Options](v3/img/equipements-assistant-etape-options){ .on-glb }

La dernière étape, **Dernières questions**, pose quelques réglages. Si des étapes ont été passées,
elle le rappelle : *Tout ce qui est fait est déjà enregistré. Il reste des étapes : sa carte le
rappellera, et vous pourrez les reprendre depuis la liste des équipements.*

| Question | Réponses |
|---|---|
| **Votre moteur a-t-il une position favorite réglée (touche My) ?** | `Oui`, `Non`, `Je ne sais pas` : voir ci-dessous. Pas pour les types sans position favorite |
| **Un capteur soleil est-il associé à ce moteur ?** | `Oui`, `Non` : *Un petit capteur posé près de l'équipement, qui le commande selon l'ensoleillement.* Pas pour les portes de garage, les portails et les interrupteurs |
| **Que doit afficher 100 % ?** | `Fermé` ou `Ouvert` : *La position de l'équipement s'affiche en pourcentage, dans le sens de votre choix.* Pas pour un type à une touche |
| **Portée radio** | de *1 fois* à *20 fois* : *Chaque répétition prolonge l'émission, comme une touche tenue un peu plus longtemps : utile pour un moteur éloigné ou lent à réagir. Sur un équipement à lames orientables, elle peut changer un trajet complet en petit pas. Dans le doute, gardez « 1 fois » : vous pourrez changer ce réglage depuis sa fiche.* |
| **Faire clignoter la LED d'état à chaque commande ?** | `Oui`, `Non`. Seulement si une LED est configurée ; sur un boîtier officiel, la question parle de la **LED bleue** (édition Wi-Fi) ou **verte** (édition Ethernet) |

La position favorite et le capteur soleil demandent une réponse : *Une réponse est nécessaire pour
valider.* `Terminer` enregistre les options et ferme l'assistant : *« nom » est prêt*, ou *« nom »
est créé* s'il reste des étapes.

### La position favorite { #position-favorite }

*Une position intermédiaire enregistrée dans le moteur : un appui sur My à l'arrêt y envoie
l'équipement.* Avec `Je ne sais pas`, l'assistant propose de vérifier : l'équipement à l'arrêt,
**■ My** ; `Il est parti vers une position` ou `Il n'a pas bougé`.

**Le moteur en a une** : il faut l'apprendre à ESPSomfy-RTS. Sinon, quand vous appuyez sur My,
le moteur part bien à sa position, mais l'appareil ne sait pas où il s'arrête : la position
affichée devient fausse.

1. `Apprendre sa position`, puis amenez l'équipement **complètement ouvert** (**▲ Monter**) : c'est
   le point de départ de la mesure. `Il est complètement ouvert`.
2. **■ My** : l'équipement part vers sa position favorite. Cliquez sur `Il s'est arrêté` **dès
   qu'il s'arrête**.
3. Le résultat s'affiche, ajustable par pas de 1 %, avec le calcul : *Clic à 4,3 s, moins 0,3 s de
   temps de réaction : 4,0 s sur 24,0 s de descente utile.* `Enregistrer cette position`.

Le moteur s'arrête tout seul, sans rien émettre : le clic donne la durée du trajet, donc la
position. Si l'équipement n'a presque pas bougé, ou est allé jusqu'au bout de sa course, la
position favorite est peut-être tout en haut, ou n'est pas réglée : l'assistant le signale.
`Plus tard` reporte l'apprentissage ; d'ici là, la position affichée sera fausse après chaque appui
sur My.

**Le moteur n'en a pas** : *Vous pouvez en créer une :*

| Choix | Effet |
|---|---|
| `La régler sur le moteur` | *Elle sera enregistrée dans le moteur : la télécommande d'origine pourra aussi s'en servir.* On choisit la position au curseur ; `Enregistrer sur le moteur` y envoie l'équipement, puis un appui long sur My l'enregistre. L'assistant demande si le moteur a fait un **bref va-et-vient** : `Oui`, ou `Non, réessayer` |
| `La simuler` | *ESPSomfy-RTS amènera lui-même l'équipement à cette position quand vous appuierez sur My. La télécommande d'origine ne la connaîtra pas.* |
| `Pas de position favorite` | rien n'est enregistré |

Ces mesures demandent les temps de course : sans eux, l'assistant propose `Mesurer les temps de
course`. Pour un store vénitien à moteur d'orientation, à moteur unique ou en mode Euro, un second
curseur règle l'**Inclinaison favorite** des lames, **à l'œil** : le chrono ne mesure que la
course. Le bouton devient `Enregistrer ces positions`. Pour un store à orientation seule, la
position favorite des lames se règle depuis sa fiche.

## Mode expert { #mode-expert }

Le menu ⋮ de la colonne bascule entre `Mode guidé` et `Mode expert`. Le choix est retenu par le
navigateur et vaut aussi pour l'appairage depuis la fiche et pour les [groupes](../groupes/creer-un-groupe.md#mode-expert).

En mode expert, la page de création perd ses textes d'aide et ouvre les **Options avancées**.
`Créer l'équipement` ouvre directement la fiche, sur l'onglet **Réglages**, avec la fenêtre
d'appairage par-dessus : `Prog` et `Il a refait un va-et-vient` (*Le second va-et-vient est le seul
retour du moteur : ce bouton l'enregistre.*). Le sens et les options sont tenus pour faits ; les
autres étapes se règlent depuis la fiche.

## Pages liées

* [Équipements](index.md)
* [La fiche d'un équipement](fiche-equipement.md)
* [Appairage et sens de rotation](appairage.md)
* [Temps de course et lames](calibration.md)
* [Télécommandes liées](liaison-telecommande.md)
* [Pièces](../pieces.md)
