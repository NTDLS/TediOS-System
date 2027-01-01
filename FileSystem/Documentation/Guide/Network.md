# Setting up the network

TightOS uses the first [network card](../Kernel/Networking.md#cards) that it finds. Without changes, the router gives it an address with DHCP.
`ipconfig` displays what it has, and so does the [control center](Desktop.md#control-center) on the taskbar, whose properties of the network write the file below.

`C:\System\Network.yaml` is for another address, or other DNS servers:

```yaml
dhcp: false
address: 192.168.1.50
mask: 255.255.255.0
gateway: 192.168.1.1
dns: [192.168.1.1, 1.1.1.1]
```

| Name | What it is |
|---|---|
| `dhcp` | `true`: the router gives the address, the mask and the gateway, and those in the file are not used. `false`: the file does. Without this line, it is `false` when there is an `address` |
| `address` | The address of this system. Take one that the router does not give to others |
| `mask` | The subnet mask, `255.255.255.0` if it is not there |
| `gateway` | The router. Without it, only systems in the same network can be reached |
| `dns` | The DNS servers, 3 at most. The next one is asked when the one before it does not answer. With DHCP, they replace those of the router |

The servers can be in one line as above, or each in a line of its own that starts with `-`.

The kernel reads the file before it uses the network, so with a fixed address it never asks DHCP. After changing the file, this uses it at once:

```
ipconfig /reload
```

When something in the file is wrong, like a gateway in another network, TightOS starts with DHCP. The start screen and `ipconfig` display the line and what is
wrong with it, and `ipconfig /reload` then changes nothing.

## Wi-Fi

This needs a card in the PC or an adapter on USB that TightOS has a [driver](../Kernel/Networking.md#cards) for. *Wireless* in the menu *Tools* displays the networks that are there: select one, click *Connect*, and type its password. When there is a connection, the
form displays the address that the router gave. *Hidden...* is for a network that does not tell its name.

In the console:

```
wifi list
wifi connect Home
wifi
```

`wifi connect` asks for the password. It can not be in the command line, where other applications could read it.

TightOS can join networks with WPA2 (AES, "Personal") and open ones, on 2.4 and 5 GHz. Not those that only have WPA3, WEP or the old WPA with TKIP, and not WPA2 "Enterprise" with a user name. The speed is that of 802.11a and 802.11g, 54 MBit/s at most.

A network that has worked is saved in `System\Wifi.yaml` on the disk that TightOS started from, and TightOS joins it by itself from then on: the one that was used last, or if it is not there, another one that is. *Forget* removes it. The file has the key that is made of the password
and the name. With this key, others can join the network too, so do not give the file away. Delete it to forget all networks.

If an adapter with a cable is connected too, the cable is used. With several for Wi-Fi, it is the one that was plugged in last.

`ipconfig /static` and `ipconfig /renew` do not change the file: what they do lasts until TightOS starts again. `install` does not replace the file.
