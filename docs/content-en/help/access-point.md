---
fr_source: 4e8439b1f8fa
---

# The fallback access point

When the controller cannot join your network, it opens **its own Wi-Fi network**: the **fallback
access point**. You connect to it with a phone or a computer, you open `http://192.168.4.1`, and
you can then set up the controller, even if it has no network at all.

This network is **local to the controller**: it has no Internet access, and it disappears as soon
as the controller has joined your network.

## When does it open? { #when }

As soon as the main connection fails or does not exist yet:

- **the very first startup**, or after a complete installation that erased the memory;
- a wrong **Wi-Fi password**, or a **router that is down**;
- an **unplugged Ethernet cable**, with no Wi-Fi fallback set up.

## How to connect to it { #connect }

1. In the list of Wi-Fi networks of your phone or computer, choose the network that **carries
   your controller's name**: it is its **hostname**, the same one it shows on your network once
   connected. If you change the hostname, the access point's name changes with it.
   
   ![access point 1](help/img/point-acces-1){ .on-glb }
   
2. Open **`http://192.168.4.1`** in a browser.

=== "v3.x"

    The hostname is chosen in the [connection wizard](../v3/controller/network/connection-wizard.md),
    at the first startup. As long as it has not been changed, the network is called **ESPSomfyRTS**.

    The access point can be **protected by a password**: see
    [Access point password](../v3/controller/network/index.md#access-point). Unless you set
    one, it stays **open**.

=== "v2.x"

    The hostname is set on the [Options](../v2/configuration/options.md) page. As long as it has
    not been changed, the network is called **ESPSomfyRTS**.

    The v2 access point is always **open**: it cannot be protected by a password.

## How to tell you are on the access point { #how-to-tell }

=== "v3.x"

    The interface's top bar shows an **AP** badge in place of the **WIFI** badge. Hovering over
    it, the tooltip says “Active emergency access point”.

    At the first startup, the [connection wizard](../v3/controller/network/connection-wizard.md)
    opens by itself.

=== "v2.x"

    The interface **does not signal** that it is running on the access point. You recognize it by
    the address `192.168.4.1` and by the Wi-Fi network you are connected to.

## The interface language { #language }

=== "v3.x"

    The access point's interface is **in English**.

    The v3 languages are packs **downloaded from GitHub**: but the access point has no Internet
    access, so the controller cannot download one at that moment. You can change the language
    once the controller is connected to your network, or
    [import a language file](../v3/controller/preferences/languages.md#import) that you have
    downloaded yourself.

=== "v2.x"

    The languages are **built into the controller**. The interface is in English by default, but
    you can **change the language directly from the access point**.

## Leaving it { #leave }

All it takes is to **join your network**:

- on v3, with the [connection wizard](../v3/controller/network/connection-wizard.md);
- on v2, from the **Network** tab, [Connection](../v2/configuration/connection.md) page.

The controller then takes an address from your router: `http://192.168.4.1` is no longer
reachable, and you have to find its new address (in your router's interface, for example).

## Not to be confused with the rescue firmware { #not-rescue }

On v3, another Wi-Fi network exists to **repair** a controller: that of the
[rescue firmware](../v3/controller/system/rescue-firmware.md). It opens after three quick power
cuts, is named **`ESPSomfy-RESCUE`** and never asks for a password. It is deliberately named
differently, so that it is not confused with the usual fallback access point, which carries your
controller's name.
