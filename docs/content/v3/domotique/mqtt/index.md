# MQTT

La page **MQTT** relie l'appareil à un **courtier MQTT**. C'est ce qui permet à un système
domotique (Home Assistant, Jeedom, Node-RED…) de **lire l'état** de vos équipements et de **les
piloter**, sans passer par l'interface web. Elle est facultative : sans MQTT, l'appareil fonctionne
normalement.

Pour ce que l'appareil publie et écoute une fois connecté, voir
[Topics publiés et commandes](topics.md).

![Page MQTT](v3/img/mqtt-page){ .on-glb }

## Le bandeau

L'interrupteur **Client MQTT** du bandeau met en marche ou coupe la connexion au courtier. Le
résumé dessous suit la saisie avant l'enregistrement. Il est affiché directement sur ordinateur et
derrière **Détails** sur tablette. Sur téléphone, le bandeau ne garde qu'une ligne : le menu ⋮
ouvre ce résumé dans un panneau.
L'icône passe au vert dès que l'interrupteur est sur `Oui`, même avant l'enregistrement. Elle ne
dit pas que la connexion au courtier est établie.

Client à `Non`, les réglages restent modifiables et s'enregistrent, mais rien n'est envoyé au
courtier.

## Ce que l'écran ne dit pas { #regles }

| Réglage | À savoir |
|---|---|
| **Hôte** | obligatoire quand le client est à `Oui` ; 64 caractères au plus |
| **Port** | de `1` à `65535` |
| **Identifiants** | 32 caractères chacun ; vides pour un courtier ouvert. L'appareil ne renvoie jamais un mot de passe enregistré : le champ masqué veut dire « inchangé » |
| <span id="topics"></span>**Topic racine** | par défaut `espsomfy-` suivi de l'identifiant de l'appareil (`espsomfy-CF8CF4`). Il ne peut pas être vide, contenir `+` ou `#`, ni commencer par `/` ou `$` : une valeur refusée est remise à l'ancienne, sélectionnée pour être corrigée, même client à `Non`. Deux appareils sur le même courtier doivent en avoir deux différents. Voir [Le sujet racine](topics.md#le-sujet-racine) |
| **Identifiant client** | vide, il est fabriqué à partir de l'adresse MAC de l'appareil (`client-…`). Ne le remplissez que si votre courtier fonde ses droits dessus ; deux clients ne doivent jamais porter le même |
| <span id="decouverte"></span>**Topic de découverte** | modifiable seulement avec **Publier la découverte** à `Oui`. Le détail des fiches publiées est dans [Auto-découverte MQTT](topics.md#auto-découverte-mqtt) |

!!! warning "La liaison n'est pas chiffrée"

    ESPSomfy-RTS ne parle que le MQTT **non chiffré** : identifiant et mot de passe circulent en
    clair. Utilisez un courtier de votre réseau local, jamais exposé sur Internet, et un compte
    dédié. Voir [pourquoi](topics.md#activer-la-connexion).

## Enregistrer

`Enregistrer` envoie tous les réglages ; l'appareil coupe alors la connexion au courtier et la
rouvre avec les nouveaux.

## Bon à savoir : comment fonctionne MQTT

!!! info "Le principe en quelques mots"

    MQTT n'est pas une conversation directe entre deux appareils : tout passe par un
    **courtier** (*broker*), un petit serveur installé chez vous, par exemple sur la machine qui
    héberge Home Assistant.

    - Chacun **publie** des messages sur des **topics**, comme des étiquettes classées en
      arborescence : `espsomfy-CF8CF4/shades/1/position`.
    - Chacun **s'abonne** aux topics qui l'intéressent. Le courtier transmet à chaque abonné les
      messages publiés sur ses topics.
    - ESPSomfy-RTS fait les deux : il **publie** l'état de ses équipements (position, direction,
      etc.) et **s'abonne** aux topics se terminant par `/set` pour recevoir vos ordres.

    Pour **lire** un état, votre plateforme s'abonne au topic de l'équipement. Pour le
    **piloter**, elle publie une valeur sur son topic `/set` : l'appareil la reçoit et envoie
    la commande radio.

    Les états sont **retenus** (*retain*) par le courtier : un client qui se connecte plus tard
    reçoit tout de suite la dernière valeur connue, sans attendre le prochain changement.
    Le topic `status` joue le rôle de témoin : il passe à `offline` quand l'appareil disparaît,
    ce qui permet à votre plateforme de le signaler.

    Pour voir ce qui circule, un outil comme [MQTT Explorer](http://mqtt-explorer.com/) affiche
    l'arborescence du courtier en direct.

## Pages liées

* [Topics publiés et commandes](topics.md)
* [Déclencheurs](../declencheurs.md)
* [Home Assistant](../home-assistant/index.md)
