# Télécommandes liées

Un moteur RTS ne dit jamais où il est. Quand vous utilisez sa télécommande d'origine, ESPSomfy-RTS
ne le sait que s'il **écoute** cette télécommande : sinon, la position affichée devient fausse au
premier appui. Lier une télécommande à un équipement, c'est lui demander de suivre ses appuis. *Une
télécommande liée continue de piloter l'équipement ; ESPSomfy-RTS l'écoute pour garder l'état
affiché à jour.*

On lie une télécommande dès la [mise en service](mise-en-service.md#telecommande), en cochant la
case proposée quand elle a été entendue, ou plus tard depuis l'onglet
[Télécommandes liées](fiche-equipement.md#remotes) de la fiche.

**15 télécommandes** au plus par équipement.

## Lier une télécommande { #lier }

![Fenêtre Lier Télécommande](v3/img/equipements-tache-lier){ .on-glb }

1. Dans l'onglet **Télécommandes liées** de la fiche, cliquez sur la tuile `Lier Télécommande`.
   La fenêtre s'ouvre déjà **en écoute** : *Recherche en cours… Appuyez sur un bouton de la
   télécommande à lier.* Si l'équipement a déjà des télécommandes liées, `Annuler` arrête
   l'écoute et affiche leur liste.
2. Appuyez sur une touche de la télécommande, près de l'appareil (**Monter** est la plus simple).
3. Dès que le signal est entendu, la télécommande est liée et l'écoute s'arrête : *Télécommande
   liée avec succès (signal : -63 dBm)*, avec son protocole, sa longueur de trame, son adresse et
   son signal.

| Résultat | Message |
|---|---|
| Rien entendu en 30 secondes | **Aucune télécommande entendue** — *Vérifiez sa pile ou rapprochez-vous de l'appareil, puis réessayez.* `Réessayer` |
| Déjà liée à cet équipement | *Cette télécommande est déjà liée à cet équipement.* |
| Liée aussi à un autre équipement | *Elle pilote aussi « nom » : une télécommande peut piloter plusieurs équipements.* La liaison se fait quand même |
| 15 places prises | *Toutes les places de télécommande de cet équipement sont prises. Déliez-en une pour en ajouter une autre.* |

Sous le résultat, la fenêtre liste les télécommandes déjà liées (*Télécommandes liées · n/15*), avec
leur signal. `Lier une autre télécommande` relance l'écoute ; `Fermer` revient à la fiche.

!!! important "Une télécommande qui commande plusieurs équipements"

    Une télécommande à plusieurs canaux, ou un canal qui commande plusieurs équipements à la fois,
    doit être liée à **chacun** de ces équipements dans l'interface. Sinon, seuls ceux qui
    l'écoutent suivent ses appuis.

## Dans la fiche { #fiche }

Chaque télécommande liée a sa tuile dans l'onglet **Télécommandes liées** : un nom à donner (*Émetteur
1* par défaut), son adresse, l'interrupteur **Répéter**, son signal et son dernier code tournant.
Le détail est dans [La fiche d'un équipement](fiche-equipement.md#remotes).

* **Répéter** demande à l'appareil de relayer cette télécommande, pour un moteur qui l'entend mal.
  Les places du répéteur (7) sont communes à tout l'appareil : voir
  [Répéteur](../../appareil/radio/index.md#repeater).
* Le **signal** est celui du dernier appui entendu. L'appareil ne le garde pas après un
  redémarrage : le navigateur affiche alors la dernière valeur qu'il a vue.
* La ligne **Télécommande entendue** de l'onglet **Général** dit quand une télécommande liée a été
  entendue pour la dernière fois.

`Délier de l'équipement`, dans le menu ⋮ d'une tuile, demande **Dissocier cette télécommande ?** —
*« nom » ne suivra plus ses appuis. Le moteur, lui, continue de lui obéir.*

## Les capteurs soleil et vent { #capteurs }

Un capteur Somfy (soleil, vent) commande le moteur par radio, comme une télécommande. Pour que la
position affichée suive ce qu'il fait faire à l'équipement (*le vent souffle trop fort, le store
remonte*), liez-le de la même façon : il faut seulement le faire émettre pendant l'écoute.

* Faire tourner l'anémomètre rapidement (un sèche-cheveux fait l'affaire).
* Couvrir puis découvrir le capteur solaire.
* Appuyer brièvement sur la touche **Prog** du capteur, s'il en a une.

## Pages liées

* [La fiche d'un équipement](fiche-equipement.md#remotes)
* [Mise en service d'un équipement](mise-en-service.md#telecommande)
* [Radio](../../appareil/radio/index.md) : le journal des trames et le répéteur
* [Déclencheurs](../../domotique/declencheurs.md) : écouter une télécommande qui ne pilote aucun
  équipement
