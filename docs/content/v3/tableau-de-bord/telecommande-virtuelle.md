# Télécommande virtuelle

La **télécommande virtuelle** pilote un équipement ou un groupe comme une vraie télécommande Somfy :
appuis maintenus, touche **Prog**, appuis simultanés des notices, simulation d'un capteur. Elle sert
quand aucune télécommande n'est sous la main : appairer un moteur neuf, régler ses fins de course,
lui ajouter une télécommande.

Elle s'ouvre par le bouton `Télécommande` du bandeau d'une [fiche d'équipement](equipements/fiche-equipement.md)
ou de [groupe](groupes/fiche-du-groupe.md), ou par `Télécommande virtuelle` dans la fiche d'une
carte du [tableau de bord](../tableau-de-bord/index.md).

![Télécommande virtuelle](v3/img/equipements-vr){ .on-glb }

## Le panneau

Le panneau s'ouvre sur le côté. Son en-tête porte le nom de la cible et, dessous, *Télécommande
virtuelle · POS: 62%* (avec l'inclinaison pour un store à lames, l'état pour un interrupteur). Si la
radio de l'appareil est désactivée, l'icône de l'en-tête passe au rouge.

En bas, deux onglets : **Télécommande** et **Avancé**. Pour un type à une touche (garage, portail,
interrupteur 1 bouton) et pour un interrupteur, il n'y a que la télécommande.

## Télécommande { #telecommande }

Une coque de télécommande Somfy, dont les touches envoient les vraies trames :

| Cible | Coque |
|---|---|
| équipement ou groupe à commandes séparées | **Situo 1** : Monter, **My**, Descendre et **Prog** |
| type à une touche (garage, portail, interrupteur 1 bouton), ou groupe dont tous les membres le sont | **Keygo** : une touche **Actionner** et **Prog** |

*Maintenir une touche répète la trame, comme sur la vraie télécommande. Prog ne part qu'après une
seconde de maintien.* Au clavier, une touche n'envoie qu'une trame.

Pour un store vénitien à moteur d'orientation, à moteur unique ou en mode Euro, une rangée
**Inclinaison** s'ajoute à côté de la coque : Monter, **My** et Descendre pour les lames. Chaque
appui envoie une seule commande, sans répétition. Son **My** amène les lames à leur inclinaison
favorite ; il n'apparaît qu'une fois celle-ci enregistrée. Un store à orientation seule n'en a pas
besoin : les touches de la coque y orientent déjà les lames.

## Avancé { #avance }

| Section | Contenu |
|---|---|
| **Appuis simultanés** | *Pour suivre la notice du moteur.* `Monter et my`, `Descendre et my`, `Monter et descendre`, `Les trois touches`. *Ces combinaisons servent aux procédures de réglage (sens de rotation, fins de course, remise à zéro) : un appui de trop peut dérégler le moteur.* |
| **Capteur** | *Simule une trame du capteur soleil et vent.* Les cases `Soleil` et `Vent`, puis `Envoyer`. Plus bas, **Indicateur soleil** : `Activer l'indicateur soleil` ou `Désactiver l'indicateur soleil` |
| **Pas à pas** | *Trames 80 bits. Un appui = un pas de la taille choisie.* `Monter par pas`, `Descendre par pas`, la **Taille du pas** de 1 à 127, et `Favori` |

Chaque combinaison est un bouton à part : il envoie en une trame le code de l'appui simultané,
comme le ferait la télécommande. Elles sont absentes pour un interrupteur, de même que le
capteur.

`Soleil` et l'indicateur soleil n'apparaissent que si l'équipement a un **Capteur solaire**
(onglet [Réglages](equipements/fiche-equipement.md#comportement) de sa fiche). Les cases reprennent l'état réel
de l'équipement à chaque ouverture ; pour un groupe, elles partent décochées.

**Pas à pas** n'apparaît que pour une cible en 80 bits. La taille du pas repart de 1 à chaque
ouverture : c'est le nombre de pas de la commande, à ne pas confondre avec la **Taille du pas** de
la fiche, qui sert au suivi de la position.

## Exemple : un moteur sans télécommande

1. Remettez le moteur à zéro, selon la notice du fabricant.
2. Créez l'équipement avec l'[assistant](equipements/mise-en-service.md), en répondant `Non, je n'en ai pas`
   à la question de la télécommande, puis `Finir plus tard`.
3. Ouvrez sa fiche, puis `Télécommande`.
4. Suivez la notice du moteur avec la coque et les appuis simultanés de l'onglet **Avancé** :
   appairage, sens, fins de course, comme avec une Telis ou une Situo.
5. Revenez à la [mise en service](equipements/mise-en-service.md#reprendre) pour les temps de course et les
   options.

## Pages liées

* [La fiche d'un équipement](equipements/fiche-equipement.md)
* [Appairage et sens de rotation](equipements/appairage.md)
* [Groupes](groupes/fiche-du-groupe.md)
* [Tableau de bord](../tableau-de-bord/index.md)
