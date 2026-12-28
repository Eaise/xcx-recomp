# Playing co-op with friends

Co-op is not finished. In the development version, the players in a room see each other in the creator's world and
fight side by side ([players](sim-online/players.md), [enemies](sim-online/enemies.md)). This page is how to get two or
more computers into one room.

There is no relay server. Your friends' games connect straight to yours, so your computer has to be reachable from
theirs: over a VPN (the easy way) or through a port forwarded on your router.

## Everyone

1. Close the game and set `coop_addon = 1` in `xcx.ini`, then start it. Use the same release of the recomp on every
   computer.
2. Press F1 and, on the Game tab, set **Online mode** to **Co-op** (friends only) or **Hybrid** (friends and simulated
   players).

## The easy way: a VPN

1. Everyone installs the same VPN that puts your computers on one private network, such as Tailscale or ZeroTier, and
   joins the same network.
2. Whoever creates the room opens F1, Game tab, and turns **Open to other computers** on.
3. They set **Address** to their own computer's address on the VPN.

## Without a VPN: port forwarding

1. Whoever creates the room turns **Open to other computers** on.
2. On their router, they forward UDP port **24872** to their computer. **Port** changes the number; forward the same
   one.
3. They set **Address** to their router's public address. A "what is my IP" page shows it.

Some internet providers share one public address between many homes. Port forwarding can't work there; use a VPN.

## Meeting up

1. Start the invite side: from the game's Online menu, create a private squad. The invite is put on the clipboard, and
   the passcode field says it was copied.
2. Send the invite to your friends.
3. Each friend joins a private squad from the Online menu and types or pastes the invite. Joining needs none of the
   network settings.

**The invite holds your address.** Send it only to friends, never post it in public.

Each new room has a new invite.

## With three or four players

Set **Co-op players** on the Game tab before creating the room: the default is 2.

When the creator leaves, the room is made again on the computer of the next in line, usually the friend who joined
first. That computer has to be reachable too: the same VPN with its own **Address** set, or its own forwarded port and
public address. Set it before joining. Without it the others can't get back in, and the squad ends.

## If it doesn't work

- A message that the port is in use or blocked: close the other copy of the game or whatever else uses the port, or
  choose another **Port**.
- A friend gets "squad not found": check that the VPN is connected on both computers, or that the router forwards the
  UDP port, and that your computer's firewall lets the game through.
- On one router, a port is forwarded to one computer only. Friends in the same house as you need no forwarding.
