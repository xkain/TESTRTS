# Restaurer le système

Réinstalle tout ou partie d'une configuration à partir d'un fichier `.backup` généré par
**Sauvegarder**. Depuis **Firmware**, le bouton **Restaurer le système** ouvre cette fenêtre
— voir [Firmware](index.md).

![Fenêtre Restauration](v3/img/systeme-fen-restauration){ .on-glb }


!!! note "Note"

    Si c'est l'**interface web elle-même** qui est endommagée (pas seulement la
    configuration), cette fenêtre ne peut pas vous aider : elle fait partie de cette même
    interface. L'interface fait partie du firmware : réinstallez-le depuis le
    [firmware de secours](firmware-de-secours.md#installer).

## Ce qu'on peut restaurer

Une ligne `Oui` / `Non` par partie du fichier choisit précisément quoi réinstaller — seules les
trois premières sont à `Oui` par défaut :

| Ligne | Contenu restauré |
|---|---|
| Équipements, groupes et pièces | Tous vos équipements déclarés et leur organisation en groupes et pièces |
| Plannings | Vos programmations horaires |
| Scènes | Vos [scènes](../../habitation/scenes/index.md) |
| Répéteurs | La liste des répéteurs radio enregistrés |
| Télécommandes écoutées | Les télécommandes et capteurs que l'appareil écoute, avec leur nom |
| Paramètres système | Nom d'hôte, NTP, préférences d'affichage, témoin LED, sécurité… |
| Paramètres réseau | Configuration Wi-Fi/Ethernet |
| Paramètres MQTT | Connexion au courtier MQTT |
| Paramètres radio | Configuration du module radio (broches, fréquence…) |

Au moins une case doit être cochée pour que le bouton **Téléverser** accepte la demande.

!!! warning "Avertissement"

    Les **mots de passe** (Wi-Fi, MQTT) ne sont **jamais inclus** dans une sauvegarde : après
    restauration des paramètres réseau ou MQTT concernés, il faudra les ressaisir
    manuellement. Restaurer sur un **nouveau matériel** ignore également les réglages
    Ethernet d'origine (broches EMAC propres à la carte précédente).

!!! warning "Avertissement"

    **Plannings** et **Scènes** suivent **Équipements, groupes et pièces** : un planning ou une
    scène vise ses équipements par numéro, il ne peut être restauré sans eux. Restaurer les
    équipements efface d'abord tous les plannings et toutes les scènes actuellement sur
    l'appareil, puis ne recharge que ceux du fichier. Une sauvegarde faite avant que vos plannings
    ou vos scènes n'existent (ou un fichier tronqué) les supprime donc, même si vous ne cherchiez
    qu'à récupérer vos équipements : la fenêtre le signale par *Absents du fichier : Oui vide la
    liste actuelle (n).* Un fichier à l'ancien format v2 n'a jamais de scènes : *Ancien format,
    sans scènes : Oui efface les scènes actuelles (n).* Il en va de même des répéteurs et des
    télécommandes écoutées quand leur ligne est à `Oui`. Voir
    [Anatomie du fichier de sauvegarde](anatomie-sauvegarde.md#règles-de-lecture) pour le détail
    technique.

## Fichier accepté

Un fichier `.backup` de moins de 64 Ko, au-delà, il est automatiquement refusé comme
invraisemblable pour un fichier de ce type. Les deux formats sont acceptés : le format
**NDJSON** des sauvegardes v3, et l'**ancien format** des sauvegardes v2.x.x, reconnu
automatiquement — voir [Anatomie du fichier de sauvegarde](anatomie-sauvegarde.md).

Si le fichier provient d'une version **antérieure à la v2.5.0**, une fenêtre d'avertissement
propose de continuer ou d'annuler : les réglages de broches radio qu'il contient ne seront alors
pas restaurés correctement, à vérifier manuellement dans [Configurer la Radio](../radio/index.md)
après coup.

## Déroulement

Après confirmation, le fichier est envoyé et traité par l'appareil. L'appareil redémarre
systématiquement après la fin du transfert, quelles que soient les cases cochées :
l'interface se referme et se reconnecte d'elle-même à son retour.

!!! warning "Avertissement"

    Comme pour une mise à jour, le transfert ne peut plus être interrompu une fois lancé —
    gardez l'appareil sous tension jusqu'à la fin.

