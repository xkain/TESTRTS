# Équipements

Un équipement est ce que pilote l'appareil : un store, un rideau, une porte de garage, un portail,
un interrupteur. Chacun a **sa propre adresse radio**, qu'il faut apprendre à son moteur : c'est
l'[appairage](appairage.md).

Les équipements se voient sur la page [Habitation](../index.md), rangés dans leur pièce, ou en liste
à plat avec le filtre **Équipements**. Un clic sur l'un d'eux ouvre sa
[fiche](fiche-equipement.md). On en ajoute par le bloc `Ajouter équipement`, en tête de la page, ou
par la ligne `Ajouter ici` d'une pièce : l'[assistant de mise en service](mise-en-service.md) s'ouvre
alors.

**30 équipements** au plus.

## Supprimer un équipement { #supprimer }

Par `Supprimer l'équipement…`, dans l'onglet [Réglages](fiche-equipement.md#zone-sensible) de sa
fiche.

| Cas | Ce qui se passe |
|---|---|
| L'équipement est membre d'un groupe | refus : *Impossible de supprimer cet équipement car il appartient à un groupe.* Retirez-le d'abord du [groupe](../groupes/fiche-du-groupe.md#retirer) |
| Sinon | **Supprimer « nom » ?** — *Cette action est définitive.* —, avec *n horaire(s) qui le visent seront aussi supprimés.* s'il est la cible de plannings, *Il sera retiré de n scène(s).* s'il fait partie de [scènes](../scenes.md), et le rappel *S'il est appairé à un moteur, désappairez-le d'abord : sinon son adresse reste dans la mémoire du moteur.* `Supprimer l'équipement` le supprime |

!!! tip "Désappairer avant de supprimer"

    Supprimer l'équipement n'efface pas l'adresse d'ESPSomfy-RTS de la mémoire du moteur. Pour
    libérer cette place, désappairez-le d'abord : voir [Désappairer](appairage.md#desappairer).

## Les types d'équipements { #types }

Le type décide du dessin, des commandes proposées et des réglages de la fiche. Chaque type est
dessiné comme sur le tableau de bord, ici à mi-course. Il se choisit dans l'assistant, par
familles, et se change dans l'onglet [Général](fiche-equipement.md#general) de la fiche.

| Dessin | Type | Ce qu'il représente | Commandes du bandeau |
| :---: | :--- | :--- | :--- |
| ![Volet](v3/img/equipements-type-volet){ .on-glb width="120" } | **Volet** | tablier à lames qui s'enroule dans un coffre | Ouvrir, My, Fermer |
| ![Store enrouleur](v3/img/equipements-type-store-enrouleur){ .on-glb width="120" } | **Store enrouleur** | toile qui s'enroule sur un tube | Ouvrir, My, Fermer |
| ![Store vénitien](v3/img/equipements-type-store-venitien){ .on-glb width="120" } | **Store vénitien** | lames orientables ; seul type à inclinaison | Ouvrir, My, Fermer, et **Orientation des lames** sauf en *Inclinaison seule* |
| ![Store banne](v3/img/equipements-type-store-banne){ .on-glb width="120" } | **Store banne** | toile qui se déploie au-dessus d'une terrasse | Ouvrir, My, Fermer |
| ![Rideau](v3/img/equipements-type-rideau){ .on-glb width="120" } | **Rideau (gauche)**, **(centre)**, **(droit)** | rideau sur tringle, selon le côté d'ouverture | Ouvrir, My, Fermer |
| ![Garage](v3/img/equipements-type-garage){ .on-glb width="120" } | **Garage (3 boutons)** | porte à commandes séparées ; **My** l'arrête | Ouvrir, My, Fermer |
| ![Garage](v3/img/equipements-type-garage){ .on-glb width="120" } | **Garage (1 bouton)** | porte à une seule touche, qui enchaîne les mouvements | Actionner |
| ![Portail](v3/img/equipements-type-portail){ .on-glb width="120" } | **Portail coulissant (gauche)**, **Portail battant**, **Portail coulissant (droit)** | portail à commandes séparées, selon son ouverture ; **My** l'arrête | Ouvrir, My, Fermer |
| ![Portail 1 bouton](v3/img/equipements-type-portail){ .on-glb width="120" } | **Portail coulissant 1 bouton (gauche)**, **Portail battant 1 bouton**, **Portail coulissant 1 bouton (droit)** | portail à une seule touche | Actionner |
| ![Interrupteur (2 boutons)](v3/img/equipements-type-interrupteur-2){ .on-glb width="120" } | **Interrupteur (2 boutons)** | contact sec : une commande de marche, une d'arrêt | Ouvrir, Fermer |
| ![Interrupteur (1 bouton)](v3/img/equipements-type-interrupteur-1){ .on-glb width="120" } | **Interrupteur (1 bouton)** | contact sec qui bascule à chaque commande | Actionner |

Un interrupteur est soit un récepteur radio, soit un relais câblé sur l'appareil : voir
[Contrôle des moteurs avec GPIO](../../materiel/controle-moteurs-gpio.md).

!!! tip "Porte de garage ou portail à une touche"

    Même si votre télécommande n'a qu'une touche, essayez d'abord le type à 3 boutons : beaucoup
    de moteurs récents le comprennent, et l'état affiché est alors bien plus fiable.

## Pages liées

* [Habitation](../index.md)
* [Mise en service d'un équipement](mise-en-service.md)
* [La fiche d'un équipement](fiche-equipement.md)
* [Appairage et sens de rotation](appairage.md)
* [Temps de course et lames](calibration.md)
* [Télécommandes liées](liaison-telecommande.md)
* [Télécommande virtuelle](../../tableau-de-bord/telecommande-virtuelle.md)
* [Groupes](../groupes/index.md)
* [Pièces](../pieces.md)
* [Plannings](../plannings.md)
