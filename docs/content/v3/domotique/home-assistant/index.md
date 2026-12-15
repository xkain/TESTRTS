# Home Assistant

La page **Home Assistant** de l'interface présente l'intégration **ESPSomfy-RTS Enhanced** et
dit comment l'installer. Elle ne règle rien sur l'appareil : tout se passe ensuite dans Home
Assistant. L'intégration a sa propre documentation, dans l'onglet
[Intégration Home Assistant](../../../home-assistant/index.md).

![Page Home Assistant de l'interface](v3/img/ha-page-appareil){ .on-glb }

## Le bandeau

Le bandeau est à gauche sur ordinateur, en haut de la page sur tablette et téléphone. Il nomme
l'intégration, **Intégration ESPSomfy-RTS Enhanced**, et rappelle qu'elle est optionnelle :
*Votre appareil fonctionne parfaitement seul.* Sous 1000 px, ce rappel et le surtitre
*Home Assistant* disparaissent.

Sur tous les écrans, le bouton bleu `Open in Marketplace on MY` ouvre directement l'intégration
dans le Marketplace de votre Home Assistant. Dessous, le prérequis : *Home Assistant 2026.11 ou
plus récent. Sur une version plus ancienne, passez par HACS.* Le lien HACS mène au site de HACS.

## Les tuiles

| Tuile | Ce qu'elle montre ou permet |
|---|---|
| **À quoi sert cette intégration ?** | deux colonnes. **Ce qu'elle apporte** : vos équipements en entités `cover` sans rien saisir, une position suivie même avec une télécommande physique, le pilotage depuis l'application, les tableaux de bord et l'assistant vocal. **Ce que vous pouvez automatiser** : trois exemples en *Quand… → …*, comme *un détecteur de fumée se déclenche → tout ouvrir pour dégager les issues*. Sur une tuile étroite, les deux colonnes s'empilent |
| **Comment l'installer depuis le Marketplace ?** | trois étapes numérotées, l'une sous l'autre : ouvrir l'intégration avec le bouton bleu **Open in Marketplace**, ou la chercher dans **Paramètres → Marketplace** ; la télécharger puis redémarrer Home Assistant ; aller dans **Paramètres → Appareils et services**, où l'appareil est découvert automatiquement. Dessous, un lien vers le dépôt GitHub de l'intégration |
| **Autre méthode : la découverte MQTT** | pour une installation qui passe déjà par un courtier MQTT. La ligne **Découverte MQTT** affiche son état, par exemple *Désactivé · se règle dans la page MQTT*, et ouvre la page [MQTT](../mqtt/index.md) |

Quand vous êtes connecté au point d'accès de l'appareil, la tuile d'installation et le bouton du
Marketplace sont masqués : il faut d'abord relier l'appareil à votre réseau.

Pour aller plus loin : [Installation et connexion](../../../home-assistant/installation.md),
[Présentation de l'intégration](../../../home-assistant/index.md).
