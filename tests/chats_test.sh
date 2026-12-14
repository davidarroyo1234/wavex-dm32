#!/bin/sh
# Chats (chats.inc): the DMR texts as conversations, one per person or talk group, and a text sent to one of them on the
# DMR channel in use (needs build/sim). Zone AT: AT1 a DMR repeater channel on TG 2141 slot 1. "dmrmsg:from,to,g,text"
# is a DMR text heard (g 1: to a talk group); "msgs" prints the texts kept, oldest first: from>to (p private), u unread,
# your own o going / s sent / f not sent, then the text. "gwtx" the last DMR destination sent (p: private), "tg" the
# channel's talk group / slot. Chats is app 250 (open:250), on "+ New message"; the chats below it, newest first.
# "+ New message": row 0 a number typed, 1 this channel, then the contacts. Multi-tap: 2 is A, 2 2 (quickly) B.
sim=${SIM:-build/sim}; fails=0; n=0
python3 - /tmp/chats_test.bin <<'PY'
import struct, sys
def rec(name, rx, tg, ts):
    r = bytearray(40); r[0:len(name)] = name.encode(); struct.pack_into('<II', r, 14, rx, rx - 7600000)
    r[26] = 2; r[27] = 1; r[28] = 1 | (0x10 if ts == 2 else 0); struct.pack_into('<I', r, 30, tg); return bytes(r)
chs = [('AT1', 438000000, 2141, 1), ('AT2', 438100000, 9, 2)]
img = bytearray(b'\xFF' * (48 * 4096))
e = bytearray(24); e[0:2] = b'AT'; struct.pack_into('<HH', e, 16, 0, len(chs))
hdr = bytearray(16); hdr[0:4] = b'WXC1'; struct.pack_into('<HH', hdr, 4, 1, len(chs)); img[0:16] = hdr; img[16:40] = e
for i in range(len(chs)): struct.pack_into('<H', img, 4096 + 2 * i, i); img[3 * 4096 + 40 * i:3 * 4096 + 40 * i + 40] = rec(*chs[i])
open(sys.argv[1], 'wb').write(img)
PY
P="v0=0,v1=4,x254=3"
AT="open:4 down ok ok"				# the zone list: WaveX, AT -> AT1
IN="dmrmsg:2431111,2141122,0,HI_DAVID dmrmsg:2140001,214,1,QRV_ON_214"	# a private text to us, then one to TG 214
JOSE="open:203 ok 5 6 6 6 7 7 7 7 3 3 down 2 4 3 1 1 1 1 ok back"	# the contact JOSE, 2431111
run() { SIM_FLASH=/nonexistent SIM_CODEC=1 SIM_CH=/tmp/chats_test.bin SIM_POKE="$P" $sim "quiet myid:2141122 $AT t:300 $1" /tmp/chats_test.rgb565 | tr -d '\n'; }
check() { n=$((n+1)); if [ "$2" = "$3" ]; then echo "ok   $1"; else echo "FAIL $1"; echo "  got  $2"; echo "  want $3"; fails=$((fails+1)); fi; }

check "two texts heard: both unread" "$(run "$IN msgs")" "2431111>2141122pu:HI DAVID;2140001>214u:QRV ON 214;|"
check "the newest chat (TG 214) opened: only its text is read" \
	"$(run "$IN open:250 down ok msgs")" "2431111>2141122pu:HI DAVID;2140001>214:QRV ON 214;|"
check "the second chat (the private one) opened: its text read" \
	"$(run "$IN open:250 down down ok msgs")" "2431111>2141122p:HI DAVID;2140001>214u:QRV ON 214;|"
check "a reply in the private chat goes to 2431111 privately, on the same channel, and shows as sent" \
	"$(run "$IN open:250 down down ok 2 t:1200 2 2 t:1200 ok t:300 gwtx msgs tg")" \
	"|2431111p|2431111>2141122p:HI DAVID;2140001>214u:QRV ON 214;2141122>2431111ps:AB;|2141/1|"
check "a reply in the talk group chat goes to TG 214 as a group text" \
	"$(run "$IN open:250 down ok 2 ok t:300 gwtx tg")" "|214|2141/1|"
check "+ New message, a number typed (7 digits): a private chat" \
	"$(run "open:250 ok 2 4 3 1 1 1 1 ok 2 ok t:300 gwtx")" "|2431111p|"
check "+ New message, a short number: a talk group" "$(run "open:250 ok 9 1 ok 2 ok t:300 gwtx")" "|91|"
check "+ New message, This channel: its own talk group" "$(run "open:250 ok up ok 2 ok t:300 gwtx")" "|2141|"
check "+ New message, an ID past 16777215 is refused (the digit not taken)" \
	"$(run "open:250 ok 1 6 7 7 7 2 1 5 9 ok 2 ok t:300 gwtx")" "|16777215p|"
check "Contacts' P2 on JOSE: his chat; a text goes to him" "$(run "$JOSE p2 2 ok t:300 gwtx")" "|2431111p|"
check "the Inbox's # on the TG 214 text: that chat (a group text back)" \
	"$(run "$IN open:248 ok # 2 ok t:300 gwtx")" "|214|"
check "the Inbox's # on the private text: that chat" "$(run "$IN open:248 down ok # 2 ok t:300 gwtx")" "|2431111p|"
check "on an FM VFO: nothing sent (a DMR channel is needed)" \
	"$(run "vfo:145500000 t:300 open:250 ok 9 1 ok 2 ok t:300 msgs")" "|"
check "Back from a chat: the list; Back again: home (not from MESSAGES)" "$(run "$IN open:250 down ok back back 2 msgs")" \
	"2431111>2141122pu:HI DAVID;2140001>214:QRV ON 214;|"
echo "$n checks, $fails failed"; [ $fails = 0 ]
