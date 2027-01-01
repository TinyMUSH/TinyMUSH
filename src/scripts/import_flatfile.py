#!/usr/bin/env python3
"""Convert the flatfile of a TinyMUX, PennMUSH, RhostMUSH or TinyMUSH 2 game into a flatfile of TinyMUSH 4.

    python3 scripts/import_flatfile.py old.flat new.flat [--channels FILE] [--mail FILE]

The original files are only read. The result can then be loaded with ./netmush --load-flatfile new.flat. What
has no equivalent is listed at the end: see docs/CONVERTING.md. Any Python since 3.8 is enough, without other modules.

TinyMUX: the versions 1 to 5 of its format, written by TinyMUX 2.x, and the files of TinyMUX 1.x, with the option --tinymux1. PennMUSH: the format with labels, since 1.7.7.
RhostMUSH: the format of its versions 3 and 4. TinyMUSH 2: the format that starts with +V. The formats were studied with the sources of TinyMUX by Stephen Dennis
(Brazilofmux) and the TinyMUX team, of PennMUSH by its developers, and of RhostMUSH by its team. No code comes from them.
"""

import argparse
import datetime
import gzip
import os
import re
import sys
import time
import unicodedata
import zlib

# Attributes of TinyMUX with the same number as here
MUX_SAME = """
1=Osucc 2=Ofail 3=Fail 4=Succ 5=*Password 6=Desc 7=Sex 8=Odrop 9=Drop 10=Okill 11=Kill 12=Asucc 13=Afail 14=Adrop 15=Akill 16=Ause 17=Charges
18=Runout 19=Startup 20=Aclone 21=Apay 22=Opay 23=Pay 24=Cost 26=Listen 27=Aahear 28=Amhear 29=Ahear 30=Last 31=Queuemax 32=Idesc 33=Enter 34=Oxenter
35=Aenter 36=Adesc 37=Odesc 38=Rquota 39=Aconnect 40=Adisconnect 41=Allowance 42=DefaultLock 44=Comment 45=Use 46=Ouse 47=Semaphore 48=Timeout
49=Quota 50=Leave 51=Oleave 52=Aleave 53=Oenter 54=Oxleave 55=Move 56=Omove 57=Amove 58=Alias 59=EnterLock 60=LeaveLock 61=PageLock 62=UseLock
63=GiveLock 64=Ealias 65=Lalias 66=Efail 67=Oefail 68=Aefail 69=Lfail 70=Olfail 71=Alfail 72=Reject 73=Away 74=Idle 75=Ufail 76=Oufail 77=Aufail
79=Tport 80=Otport 81=Oxtport 82=Atport 84=Logindata 85=TportLock 86=DropLock 87=ReceiveLock 88=Lastsite 89=Inprefix 90=Prefix 91=Infilter 92=Filter
93=LinkLock 94=TeloutLock 95=Forwardlist 96=Mailfolders 97=UserLock 98=ParentLock 99=ControlLock 100=Va 101=Vb 102=Vc 103=Vd 104=Ve 105=Vf 106=Vg
107=Vh 108=Vi 109=Vj 110=Vk 111=Vl 112=Vm 113=Vn 114=Vo 115=Vp 116=Vq 117=Vr 118=Vs 119=Vt 120=Vu 121=Vv 122=Vw 123=Vx 124=Vy 125=Vz 129=Gfail
130=Ogfail 131=Agfail 132=Rfail 133=Orfail 134=Arfail 135=Dfail 136=Odfail 137=Adfail 138=Tfail 139=Otfail 140=Atfail 141=Tofail 142=Otofail
143=Atofail 200=Lastpage 201=Mailsucc 202=Amail 203=Signature 204=Daily 208=Mailcurf 209=SpeechLock 211=Mailflags 212=Destroyer 213=Newobjs 216=Exitto
217=ChownLock 220=Vrml_url 221=Htdesc
""".split()

# Attributes of the server: no other one can have these names
OUR_ATTRIBUTES = """
Aahear Aclientdata Aclone Aconnect Adesc Adfail Adisconnect Adrop Aefail Aenter Afail Agfail Ahear Akill Aleave Alfail Alias Allowance Amail Amhear
Amove Apay Arfail Asucc Atfail Atofail Atport Aufail Ause Away BuildWarnings Charges ChownLock Comment Conformat ControlLock Cost Daily DarkLock
DefaultLock Desc Destroyer Dfail Drop DropLock Ealias Efail Enter EnterLock Exitformat Exitto Fail Filter FollowLock Forwardlist Gfail GiveLock
HeardLock HearsLock Htdesc Idesc Idle Infilter InheritDropLock InheritEnterLock InheritGiveLock InheritLeaveLock InheritLock InheritReceiveLock
InheritSpeechLock InheritTeloutLock InheritTportLock InheritUseLock Inprefix Kill KnownLock KnowsLock Lalias Last Lastip Lastpage Lastsite Leave
LeaveLock Lfail LinkLock Listen Logindata Mailcurf Mailflags Mailfolders Mailmsg Mailsub Mailsucc Mailto Move MovedLock MovesLock Name Nameformat
Newobjs Odesc Odfail Odrop Oefail Oenter Ofail Ogfail Okill Oleave Olfail Omove Opay OpenLock Orfail Osucc Otfail Otofail Otport Oufail Ouse Oxenter
Oxleave Oxtport Pagegroup PageLock ParentLock Pay Prefix Progcmd Propdir Queuemax Quota ReceiveLock Reject Rfail Rquota Runout Semaphore Sex Signature
Speechformat SpeechLock Startup Succ TeloutLock Tfail Timeout Tofail Tport TportLock Ufail Use UseLock UserLock Va Vb Vc Vd Ve Vf Vg Vh Vi Vj Vk Vl Vm
Vn Vo Vp Vq Vr Vrml_url Vs Vt Vu Vv Vw Vx Vy Vz
""".split()

COLORS = """
aliceblue=f0f8ff antiquewhite=faebd7 aqua=00ffff aquamarine=7fffd4 azure=f0ffff beige=f5f5dc bisque=ffe4c4 blanchedalmond=ffebcd blue=0000ff
blueviolet=8a2be2 brown=a52a2a burlywood=deb887 cadetblue=5f9ea0 chartreuse=7fff00 chocolate=d2691e coral=ff7f50 cornflowerblue=6495ed cornsilk=fff8dc
crimson=dc143c cyan=00ffff darkblue=00008b darkcyan=008b8b darkgoldenrod=b8860b darkgray=a9a9a9 darkgreen=006400 darkgrey=a9a9a9 darkkhaki=bdb76b
darkmagenta=8b008b darkolivegreen=556b2f darkorange=ff8c00 darkorchid=9932cc darkred=8b0000 darksalmon=e9967a darkseagreen=8fbc8f darkslateblue=483d8b
darkslategray=2f4f4f darkslategrey=2f4f4f darkturquoise=00ced1 darkviolet=9400d3 deeppink=ff1493 deepskyblue=00bfff dimgray=696969 dimgrey=696969
dodgerblue=1e90ff firebrick=b22222 floralwhite=fffaf0 forestgreen=228b22 fuchsia=ff00ff gainsboro=dcdcdc ghostwhite=f8f8ff gold=ffd700
goldenrod=daa520 gray=808080 green=008000 greenyellow=adff2f grey=808080 honeydew=f0fff0 hotpink=ff69b4 indianred=cd5c5c indigo=4b0082 ivory=fffff0
khaki=f0e68c lavender=e6e6fa lavenderblush=fff0f5 lawngreen=7cfc00 lemonchiffon=fffacd lightblue=add8e6 lightcoral=f08080 lightcyan=e0ffff
lightgoldenrodyellow=fafad2 lightgray=d3d3d3 lightgreen=90ee90 lightgrey=d3d3d3 lightpink=ffb6c1 lightsalmon=ffa07a lightseagreen=20b2aa
lightskyblue=87cefa lightslategray=778899 lightslategrey=778899 lightsteelblue=b0c4de lightyellow=ffffe0 lime=00ff00 limegreen=32cd32 linen=faf0e6
magenta=ff00ff maroon=800000 mediumaquamarine=66cdaa mediumblue=0000cd mediumorchid=ba55d3 mediumpurple=9370db mediumseagreen=3cb371
mediumslateblue=7b68ee mediumspringgreen=00fa9a mediumturquoise=48d1cc mediumvioletred=c71585 midnightblue=191970 mintcream=f5fffa mistyrose=ffe4e1
moccasin=ffe4b5 navajowhite=ffdead navy=000080 oldlace=fdf5e6 olive=808000 olivedrab=6b8e23 orange=ffa500 orangered=ff4500 orchid=da70d6
palegoldenrod=eee8aa palegreen=98fb98 paleturquoise=afeeee palevioletred=db7093 papayawhip=ffefd5 peachpuff=ffdab9 peru=cd853f pink=ffc0cb plum=dda0dd
powderblue=b0e0e6 purple=800080 rebeccapurple=663399 red=ff0000 rosybrown=bc8f8f royalblue=4169e1 saddlebrown=8b4513 salmon=fa8072 sandybrown=f4a460
seagreen=2e8b57 seashell=fff5ee sienna=a0522d silver=c0c0c0 skyblue=87ceeb slateblue=6a5acd slategray=708090 slategrey=708090 snow=fffafa
springgreen=00ff7f steelblue=4682b4 tan=d2b48c teal=008080 thistle=d8bfd8 tomato=ff6347 turquoise=40e0d0 violet=ee82ee wheat=f5deb3 white=ffffff
whitesmoke=f5f5f5 yellow=ffff00 yellowgreen=9acd32
""".split()

# Number: name, for the attributes of TinyMUX that have another number here, or no equivalent. '=' is an attribute of ours
MUX_OTHER = """
78=PFAIL 83=PRIVS 127=GETLOCK 128=MAILLOCK_FAIL 145=OBFDESC 146=HSSDESC 147=UMBRADESC 148=SHROUDDESC 149=COMJOIN 150=COMLEAVE 151=COMON
152=COMOFF 198=CMDCHECK 199=MONIKER 214=SAYSTRING 215=SPEECHMOD 222=REASON 225=MAILLOCK 227=LASTWHISPER 228=ADESTROY 229=APARENT 230=ACREATE
231=VISIBLELOCK 232=PRONOUN 233=GMCP 234=PROTECTNAME 240=IDLETIMEOUT 244=DESCFORMAT 250=RLEVEL 252=VLIST 254=STRUCT
""".split()
MUX_MOVED = {144: "Lastip", 226: "OpenLock", 241: "Exitformat", 242: "Conformat", 243: "Nameformat"}
MUX_DROPPED = {25, 43, 200, 205, 206, 207, 210, 212, 213, 224, 227, 252, 253, 254, 255}
MUX_LOCKS = {127, 225, 231}

WORD1 = """
0x8=TRANSPARENT 0x10=WIZARD 0x20=LINK_OK 0x40=DARK 0x80=JUMP_OK 0x100=STICKY 0x200=DESTROY_OK 0x400=HAVEN 0x800=QUIET 0x1000=HALTED 0x2000=TRACE
0x4000=GOING 0x8000=MONITOR 0x10000=MYOPIC 0x20000=PUPPET 0x40000=CHOWN_OK 0x80000=ENTER_OK 0x100000=VISUAL 0x200000=IMMORTAL 0x800000=OPAQUE
0x1000000=VERBOSE 0x2000000=INHERIT 0x4000000=NOSPOOF 0x8000000=ROBOT 0x10000000=SAFE 0x20000000=ROYALTY 0x40000000=AUDIBLE 0x80000000=TERSE
""".split()
WORD2 = """
0x1=KEY 0x2=ABODE 0x8=UNFINDABLE 0x10=PARENT_OK 0x20=LIGHT 0x100=AUDITORIUM 0x200=ANSI 0x400=HEAD 0x800=FIXED 0x1000=UNINSPECTED 0x8000=NOBLEED
0x10000=STAFF 0x40000=GAGGED 0x80000=OPEN_OK 0x100000=COLOR256 0x400000=COLOR24BIT 0x1000000=VACATION 0x4000000=HTML 0x8000000=BLIND
0x10000000=SUSPECT 0x80000000=SLAVE
""".split()
WORD3 = ["0x40000=NAVIGABLE"] + [f"{0x400000 << i:#x}=MARKER{i}" for i in range(10)]
# Bits that need no report: the server finds them again, or they are about a connection
MUX_SILENT = (0x400000, 0x4 | 0x40 | 0x80 | 0x2000 | 0x4000 | 0x20000 | 0x200000 | 0x2000000 | 0x20000000 | 0x40000000, 0x1000)
MUX_UNKNOWN = """
0x1=OBF 0x2=HSS 0x4=UMBRA 0x8=SHROUD 0x10=MATRIX 0x20=MEDIUM 0x40=DEAD 0x80=FAE 0x100=CHIMERA 0x200=PEERING 0x400=SITEMON 0x800=CMDCHECK
0x2000=ALONE 0x4000=NOEXAMINE 0x8000=NOMODIFY 0x10000=INDESTRUCTIBLE 0x20000=NOEVAL
""".split()
MUX_POWERS = """
0x1=quota 0x2=chown_anything 0x4=announce 0x8=boot 0x10=halt 0x20=control_all 0x40=expanded_who 0x80=see_all 0x100=find_unfindable 0x200=free_money
0x400=free_quota 0x800=hide 0x1000=idle 0x2000=search 0x4000=long_fingers 0x8000=prog 0x20000=link_to_anything 0x80000=comm_all 0x100000=see_queue
0x200000=see_hidden 0x400000=watch_logins 0x800000=poll 0x1000000=no_destroy 0x2000000=guest 0x4000000=pass_locks 0x8000000=stat_any
0x10000000=steal_money 0x20000000=tel_anywhere 0x40000000=tel_anything 0x80000000=unkillable
""".split()
MUX_LOST_POWERS = {0x10000: "siteadmin", 0x40000: "monitor_dark"}

ATTR_FLAGS = """
0x1=odark 0x2=dark 0x4=wizard 0x8=hidden 0x10=internal 0x40=locked 0x100=no_command 0x200=god 0x800=visual 0x1000=no_inherit 0x2000=html
0x4000=no_parse 0x8000=regexp 0x10000=no_clone 0x20000=const 0x40000=case 0x80000=trace
""".split()

# Other names of our attributes, in configs/alias.conf
OUR_ALIASES = set("""
ADEATH ADESCRIBE AFAILURE APAYMENT ASUCCESS DEATH DESCRIBE FAILURE FORWARD IDESCRIBE ODEATH ODESCRIBE OFAILURE OPAYMENT OSUCCESS PAYMENT SUCCESS
""".split())

PENN_ATTRIBUTES = """
AAHEAR ACLONE ACONNECT ADISCONNECT ADROP AEFAIL AENTER AHEAR ALEAVE ALFAIL ALIAS AMAIL AMHEAR AMOVE ATPORT AUFAIL AUSE AWAY CHARGES COMMENT CONFORMAT
COST DROP EALIAS EFAIL ENTER EXITFORMAT FILTER FORWARDLIST IDLE INFILTER INPREFIX LALIAS LAST LASTIP LASTSITE LEAVE LFAIL LISTEN MAILFOLDERS MOVE
NAMEFORMAT ODROP OEFAIL OENTER OLEAVE OLFAIL OMOVE OTPORT OUFAIL OUSE OXENTER OXLEAVE OXTPORT PREFIX RQUOTA RUNOUT SEMAPHORE SEX STARTUP TPORT UFAIL
USE VRML_URL ADESCRIBE=ADESC AFAILURE=AFAIL ASUCCESS=ASUCC APAYMENT=APAY DESCRIBE=DESC FAILURE=FAIL IDESCRIBE=IDESC ODESCRIBE=ODESC OFAILURE=OFAIL
OSUCCESS=OSUCC OPAYMENT=OPAY PAYMENT=PAY SUCCESS=SUCC EXITTO DESTINATION=EXITTO MAILSIGNATURE=SIGNATURE XYXXY=*PASSWORD
""".split()
PENN_DROPPED = {"LASTPAGED", "LASTFAILED", "LASTLOGOUT", "QUEUE", "MAILCURF"}
PENN_ATTR_FLAGS = """
no_command no_inherit private=no_inherit no_clone wizard visual mortal_dark=hidden hidden regexp case locked no_name noname=no_name debug=trace
""".split()
PENN_SILENT_ATTR_FLAGS = {"prefixmatch", "public", "nearby", "branch", "root", "quiet", "veiled", "nodump", "internal", "standard", "no_debug", "enum", "limit"}
PENN_FLAGS = """
CHOWN_OK DARK GOING HAVEN TRUST=INHERIT INHERIT LINK_OK OPAQUE QUIET STICKY UNFINDABLE VISUAL WIZARD SAFE AUDIBLE DEBUG=TRACE ENTER_OK HALT=HALTED LIGHT
ROYALTY TRANSPARENT VERBOSE ANSI COLOR=ANSI COLOUR=ANSI MONITOR HEAR_CONNECT=WATCHER NOSPOOF PARANOID=NOSPOOF GAGGED MYOPIC TERSE FIXED
ON-VACATION=VACATION SUSPECT DESTROY_OK PUPPET ABODE JUMP_OK TEL_OK=JUMP_OK UNINSPECTED OPEN_OK ORPHAN HEAD=HEAD STAFF
""".split()
PENN_SILENT_FLAGS = {"CONNECTED", "NO_COMMAND", "GOING_TWICE", "KEEPALIVE", "NO_WARN", "NOACCENTS", "FLOATING", "TRACK_MONEY", "NO_LOG", "XTERM256"}
PENN_POWERS = """
ANNOUNCE BOOT BUILDER CHAT_PRIVS=comm_all GUEST HALT HIDE IDLE IMMORTAL=unkillable LINK_ANYWHERE=link_to_anything LONG_FINGERS NO_PAY=free_money
NO_QUOTA=free_quota OPEN_ANYWHERE POLL QUOTAS=quota SEARCH SEE_ALL SEE_QUEUE TPORT_ANYTHING=tel_anything TPORT_ANYWHERE=tel_anywhere SQL_OK=use_sql
""".split()
PENN_LOCKS = """
BASIC=DefaultLock ENTER=EnterLock USE=UseLock ZONE=ControlLock PAGE=PageLock TELEPORT=TportLock SPEECH=SpeechLock PARENT=ParentLock LINK=LinkLock
LEAVE=LeaveLock DROP=DropLock GIVE=GiveLock RECEIVE=ReceiveLock FOLLOW=FollowLock OPEN=OpenLock CHOWN=ChownLock
""".split()

# RhostMUSH has the numbers of TinyMUX until 125, except two of them, then others
RHOST_MOVED = """
96=ControlLock 159=Gfail 160=Ogfail 161=Agfail 162=Rfail 163=Orfail 164=Arfail 165=Dfail 166=Odfail 167=Adfail 168=Tfail 169=Otfail 170=Atfail
171=Tofail 172=Otofail 174=Atofail 193=Signature 199=SpeechLock 203=DarkLock 217=OpenLock 218=ChownLock 224=Conformat 225=Exitformat 245=Nameformat
246=Lastip 248=Exitto 2100000005=Amail
""".split()
RHOST_OTHER = ["78=PFAIL"] + [f"{129 + i}=Z{chr(65 + i)}" for i in range(26)] + """
127=GUILD 156=EMAIL 194=ADESC2 195=PAYLIM 196=RSRVDESC2 197=RACE 198=CMDCHECK 200=SFAIL 201=ASFAIL 204=STOUCH 205=SATOUCH 206=SOTOUCH 207=SLISTEN
208=SALISTEN 209=SOLISTEN 210=STASTE 211=SATASTE 212=SOTASTE 213=SSMELL 214=SASMELL 215=SOSMELL 219=CAPTION 220=ANSINAME 223=RECEIVELIM
226=DARKEXITFORMAT 229=ALTNAME 231=INVTYPE 236=SAYSTRING 247=SPAMPROTECT 249=PROTECTNAME 250=TITLECAPTION 2100000002=MFAIL 2100000004=WIREQUEUEMAX
""".split()
RHOST_LOCKS = """
157=MailLock 158=ShareLock 189=ZoneToLock 190=TwinkLock 216=DropToLock 230=AltNameLock 234=GiveToLock 235=GetFromLock
""".split()
RHOST_WORDS = ("""
0x8=TRANSPARENT 0x10=WIZARD 0x20=LINK_OK 0x40=DARK 0x80=JUMP_OK 0x100=STICKY 0x200=DESTROY_OK 0x400=HAVEN 0x800=QUIET 0x1000=HALTED 0x2000=TRACE
0x8000=MONITOR 0x10000=MYOPIC 0x20000=PUPPET 0x40000=CHOWN_OK 0x80000=ENTER_OK 0x100000=VISUAL 0x200000=WIZARD 0x800000=OPAQUE 0x1000000=VERBOSE
0x2000000=INHERIT 0x4000000=NOSPOOF 0x8000000=ROBOT 0x10000000=SAFE 0x20000000=CONTROL_OK 0x40000000=AUDIBLE 0x80000000=TERSE
""", """
0x1=KEY 0x2=ABODE 0x8=UNFINDABLE 0x10=PARENT_OK 0x20=LIGHT 0x100=ROYALTY 0x80000=FIXED 0x2000000=ANSI 0x4000000=ANSI 0x10000000=SUSPECT
0x20000000=STAFF 0x80000000=SLAVE
""", "0x2000=STOP", """
0x8=COMMANDS 0x10=MARKER0 0x20=MARKER1 0x40=MARKER2 0x80=MARKER3 0x100=MARKER4 0x200=MARKER5 0x400=MARKER6 0x800=MARKER7 0x1000=MARKER8
0x2000=MARKER9 0x4000=BOUNCE 0x100000=BLIND 0x800000=COLOR256 0x8000000=COLOR24BIT
""")
# What these flags did is lost: the person who imports the game must know it
RHOST_LOST = ("", """
0x400=GUILDMASTER 0x4000=SCLOAK 0x8000=CLOAK 0x10000=FUBAR 0x20000=INDESTRUCTABLE 0x40000=NO_YELL 0x800000=BYEROOM 0x1000000=WANDERER
""", """
0x4=NOPOSSESS 0x80=NOEXAMINE 0x100=NOMODIFY 0x200=CMDCHECK 0x800=PRIVATE 0x1000=NOMOVE 0x10000=AUDIT 0x4000000=SPOOF
0x10000000=ZONECONTENTS 0x20000000=NOWHO 0x40000000=ANONYMOUS
""", "0x2=LOGIN 0x20000=NONAME 0x40000=ZONEPARENT 0x80000=SPAMMONITOR 0x200000=NOCODE")
# Two bits for each power, in the third to the fifth words of toggles: 0 is off, and the others are ranks
RHOST_POWERS = ("""
0=quota 6=chown_anything 8=expanded_who 10=see_all 14=see_queue 16=free_quota 18=tel_anything 20=tel_anywhere 22=long_fingers 26=boot 28=steal_money
30=see_queue
""", """
2=tel_anywhere 4=tel_anything 8=stat_any 10=announce 16=halt 18=halt 22=unkillable 24=search 28=find_unfindable
""", "2=hide 6=tel_anywhere 8=see_all")
RHOST_LOST_POWERS = ("2=CHOWN_ME 4=CHOWN_ANYWHERE 12=NOFORCE 24=NO_BOOT", """
0=SHUTDOWN 6=PCREATE 12=EXECSCRIPT 14=FREE_PAGE 20=FORMATTING 26=SECURITY 30=WRAITH
""", "0=PURGE 4=NOWHO 10=API 12=MONITORAPI 14=WIZ_IDLE 16=WIZ_SPOOF 18=USE_FREELIST 20=ANSINAME")
RHOST_ATTR_FLAGS = """
0x1=odark 0x2=dark 0x4=wizard 0x8=hidden 0x10=internal 0x40=locked 0x100=no_command 0x200=god 0x400=wizard 0x800=wizard 0x2000=wizard 0x4000=wizard
0x8000=no_inherit 0x20000=visual 0x80000=hidden 0x200000=no_clone 0x400000=no_parse 0x800000=locked 0x20000000=regexp
""".split()
RHOST_LOST_ATTR_FLAGS = "0x1000000=USELOCK 0x8000000=ATRLOCK 0x10000000=LOGGED".split()

# TinyMUSH 2 has the first word of flags of TinyMUX, but this one.
OLD_WORD1 = [word for word in WORD1 if not word.endswith("=ROYALTY")] + ["0x20000000=CONTROL_OK"]
OLD_WORD2 = """
0x1=KEY 0x2=ABODE 0x8=UNFINDABLE 0x10=PARENT_OK 0x20=LIGHT 0x100=ZONE 0x200=STOP 0x400=COMMANDS 0x800=BOUNCE 0x1000=UNINSPECTED 0x8000=NOBLEED
0x10000=HTML 0x40000=ANSI 0x80000=NOBLEED 0x8000000=BLIND 0x10000000=SUSPECT 0x80000000=SLAVE
""".split()
OLD_SILENT = 0x4 | 0x40 | 0x80 | 0x20000 | 0x20000000 | 0x40000000
OLD_MOVED = {208: "Newobjs", 209: "Conformat", 210: "Exitformat"}
OLD_DROPPED = {25, 43, 205, 206, 207, 211, 253, 255}
# Functions that have another name here: the new ones of this name do something else
OLD_FUNCTIONS = {"V": {"hasattr": "hasattrp", "iter": "parse", "list": "loop"}, "X": {"ifelse": "nonzero", "pmatch": "pfind", "iter": "parse", "list": "loop"}}

MAIL_DAYS = 14          # mail_expiration of the server, if the game does not change it
MAX_TEXT = 16384 - 1    # LBUF_SIZE of the server, in bytes
MAX_ATTR_NAME = 31      # VNAME_SIZE
FIRST_USER_ATTR = 256
TYPES = {0: "room", 1: "thing", 2: "exit", 3: "player"}
PENN_TYPES = {1: "room", 2: "thing", 4: "exit", 8: "player"}


class ImportFailure(Exception):
    """A file that cannot be converted"""


def pairs(words, number=False):
    """NAME=VALUE words as a dictionary. A word alone is its own value"""
    split = (word.split("=", 1) if "=" in word else (word, word) for word in words)
    return {int(a, 0) if number else a: b for a, b in split}


def to_text(data):
    """The bytes of an old file as text: UTF-8, or else the character set of Windows, which has all of Latin-1"""
    for charset in ("utf-8", "cp1252", "latin-1"):
        try:
            return data.decode(charset)
        except UnicodeDecodeError:
            pass


# ---------------------------------------------------------------- Report

class Report:
    """What the person who imports the game has to know, with some examples of each case"""

    def __init__(self):
        self.lines = {}

    def add(self, message, example=None):
        self.lines.setdefault(message, []).append(example)

    def text(self):
        result = []

        for message, examples in self.lines.items():
            names = list(dict.fromkeys(e for e in examples if e))
            more = f"... ({len(names)})" if len(names) > 8 else ""
            result.append(f"- {message}" + (": " + ", ".join(names[:8]) + more if names else ""))

        return "\n".join(result)


# ---------------------------------------------------------------- Colors

RESET = "\x1b[0m"
STYLES = {"h": "1", "u": "4", "f": "5", "i": "7"}


class Color:
    """Colors and styles in use at one place of a text"""

    def __init__(self, styles="", fg="", bg=""):
        self.styles, self.fg, self.bg = styles, fg, bg

    def codes(self):
        """The escape sequence that sets them all"""
        found = [STYLES[c] for c in self.styles]
        found += ["3" + self.fg] if self.fg else []
        found += ["4" + self.bg] if self.bg else []
        return f"\x1b[{';'.join(found)}m" if found else ""


def color_number(number):
    """One of the 256 colors, as what follows 3 or 4 in the sequence"""
    return str(number) if number < 8 else f"8;5;{number}"


def color_rgb(rgb):
    return f"8;2;{rgb[0]};{rgb[1]};{rgb[2]}"


def palette(number):
    """Red, green and blue of one of the 256 colors"""
    if number < 16:
        level = 255 if number >= 8 else 187
        low = 85 if number >= 8 else 0
        return [level if number & bit else low for bit in (1, 2, 4)]

    if number >= 232:
        return [8 + 10 * (number - 232)] * 3

    number -= 16
    return [0 if n == 0 else 55 + 40 * n for n in (number // 36, number // 6 % 6, number % 6)]


def mux_colors(text):
    """Replace the private characters that TinyMUX uses for its colors, since the version 3 of its format"""
    def sequence(found):
        color, result = Color(), ""
        numbers, rgb = {"fg": None, "bg": None}, {"fg": None, "bg": None}

        for c in map(ord, found.group(0)):
            if c == 0xF500:
                color, result = Color(), RESET
                numbers, rgb = {"fg": None, "bg": None}, {"fg": None, "bg": None}
            elif c in (0xF501, 0xF504, 0xF505, 0xF507):
                color.styles += {0xF501: "h", 0xF504: "u", 0xF505: "f", 0xF507: "i"}[c]
            elif 0xF600 <= c <= 0xF7FF:
                side = "fg" if c < 0xF700 else "bg"
                numbers[side], rgb[side] = c & 0xFF, None
            elif c >= 0xF0000:
                code = c - 0xF0000

                if mux_colors.version >= 5:
                    side = "fg" if code < 0x2000 else "bg"
                    value = rgb[side] or [0, 0, 0]

                    if code & 0x1000:
                        value = [value[0] & 0xF0 | code >> 8 & 0xF, value[1], code & 0xFF]
                    else:
                        value = [(code >> 8 & 0xF) << 4, code & 0xFF, value[2]]
                else:
                    side = "fg" if code < 0x300 else "bg"
                    value = rgb[side] or palette(numbers[side] or 0)
                    value[(code >> 8) % 3] = code & 0xFF

                rgb[side] = value

        for side in ("fg", "bg"):
            if rgb[side]:
                setattr(color, side, color_rgb(rgb[side]))
            elif numbers[side] is not None:
                setattr(color, side, color_number(numbers[side]))

        return result + color.codes()

    return re.sub("[\uf500-\uf507\uf600-\uf7ff\U000f0000-\U000f3fff]+", sequence, text)


def penn_colors(text, report):
    """Replace the marks of PennMUSH by the sequences of a terminal"""
    names = pairs(COLORS)
    stack = [Color()]

    def one_color(spec):
        """The end of a color that begins with # or +, and its value"""
        found = re.match(r"#([0-9A-Fa-f]{6})|\+(\w+)|(\d+)", spec)

        if not found:
            return 1, None

        if found.group(3):
            return found.end(), color_number(int(found.group(3)) & 0xFF)

        name = (found.group(2) or "").lower()
        digits = found.group(1) or names.get(name)

        if re.fullmatch(r"xterm\d+", name):
            return found.end(), color_number(int(name[5:]) & 0xFF)

        if not digits:
            report.add("Unknown colors, removed", name)
            return found.end(), None

        return found.end(), color_rgb([int(digits[i:i + 2], 16) for i in (0, 2, 4)])

    def mark(found):
        kind, spec = found.group(1), found.group(2)

        if kind != "c":
            return ""

        if spec.startswith("/"):
            stack[1:] = [] if spec == "/a" else stack[1:-1]
            return RESET + stack[-1].codes()

        old = stack[-1]
        new = Color(old.styles, old.fg, old.bg)
        side, i = "fg", 0

        while i < len(spec):
            c = spec[i]

            if c in "#+" or c.isdigit():
                size, value = one_color(spec[i:])
                i += size

                if value:
                    setattr(new, side, value)

                continue

            if c == "!" or c == "/":
                side = "bg"
            elif c in STYLES:
                new.styles += "" if c in new.styles else c
            elif c.lower() in STYLES:
                new.styles = new.styles.replace(c.lower(), "")
            elif c == "n":
                new = Color()
            elif c.lower() in "xrgybmcw":
                setattr(new, "fg" if c.islower() else "bg", str("xrgybmcw".index(c.lower())))
            elif c in "dD":
                setattr(new, "fg" if c == "d" else "bg", "")

            i += 1

        stack.append(new)
        return (RESET if old.codes() else "") + new.codes()

    if "\x02" not in text:
        return text

    return re.sub("\x02(.)([^\x02\x03]*)\x03", mark, text, flags=re.S)


# ---------------------------------------------------------------- Locks

class LockFailure(Exception):
    """A condition that has no equivalent here"""


NEVER = ("and", ("is", 1), ("not", ("is", 1)))


class LockParser:
    """The locks of PennMUSH, as a tree. 'eval' gets the text of a function that must give 1, and returns the name of its attribute"""

    def __init__(self, text, attribute, evaluate):
        self.text, self.attribute, self.evaluate = text.strip(), attribute, evaluate
        self.i = 0

    def parse(self):
        """None is a lock that lets everyone pass"""
        if not self.text or self.text.upper() in ("*UNLOCKED*", "#TRUE"):
            return None

        tree = self.either()

        if self.i < len(self.text):
            raise LockFailure

        return tree

    def peek(self):
        while self.text[self.i:self.i + 1].isspace():
            self.i += 1

        return self.text[self.i:self.i + 1]

    def series(self, sign, name, part):
        tree = part()

        while self.peek() == sign:
            self.i += 1
            tree = (name, tree, part())

        return tree

    def either(self):
        return self.series("|", "or", self.both)

    def both(self):
        return self.series("&", "and", self.one)

    def one(self):
        c = self.peek()

        if c == "!":
            self.i += 1
            return ("not", self.one())

        if c == "(":
            self.i += 1
            tree = self.either()

            if self.peek() != ")":
                raise LockFailure

            self.i += 1
            return tree

        kind = {"=": "same", "+": "carry", "$": "owner", "@": "lock"}.get(c)

        if kind:
            self.i += 1
            self.peek()

        start, quoted = self.i, False

        while self.i < len(self.text) and (quoted or self.text[self.i] not in "&|)"):
            if self.text[self.i] == "\\" and quoted:
                self.i += 1
            elif self.text[self.i] == '"':
                quoted = not quoted

            self.i += 1

        word = self.text[start:self.i].strip()
        found = re.fullmatch(r"#(\d+)", word)

        if found:
            return (kind or "is", int(found.group(1)))

        if kind == "lock":
            return self.function(re.fullmatch(r"#(\d+)/(\w+)", word), lambda m: f"elock(#{m.group(1)}/{self.lock_name(m.group(2))},%#)")

        if kind:
            raise LockFailure

        return self.condition(word)

    @staticmethod
    def lock_name(name):
        ours = pairs(PENN_LOCKS).get(name.upper())

        if not ours:
            raise LockFailure

        return ours

    def function(self, found, text):
        if not found:
            raise LockFailure

        return ("eval", self.evaluate(text(found)), "1")

    def condition(self, word):
        if word.upper() == "#TRUE":
            return ("not", NEVER)

        if word.upper() == "#FALSE":
            return NEVER

        found = re.fullmatch(r"(?s)(\w+)\^(.+)", word)

        if found:
            kind, value = found.group(1).upper(), found.group(2).strip('"')

            if re.search(r"[][(){}%\\,;]", value):
                raise LockFailure

            if kind == "TYPE" and value.upper() in ("PLAYER", "THING", "ROOM", "EXIT"):
                return self.function(found, lambda m: f"hastype(%#,{value.upper()})")

            if kind == "FLAG" and value.upper() in pairs(PENN_FLAGS):
                return self.function(found, lambda m: f"hasflag(%#,{pairs(PENN_FLAGS)[value.upper()]})")

            if kind == "POWER" and value.upper() in pairs(PENN_POWERS):
                return self.function(found, lambda m: f"haspower(%#,{pairs(PENN_POWERS)[value.upper()].lower()})")

            if kind == "NAME":
                return self.function(found, lambda m: f"strmatch(name(%#),{value})")

            if kind == "DBREFLIST":
                return self.function(found, lambda m: f"t(member(v({self.attribute(value)}),%#))")

            raise LockFailure

        found = re.fullmatch(r"(?s)([^:/]+)([:/])(.*)", word)

        if not found or re.search(r"[&|()]", found.group(3)):
            raise LockFailure

        return ("attr" if found.group(2) == ":" else "eval", self.attribute(found.group(1).strip()), found.group(3).strip('"'))


LOCK_SIGNS = {"same": "=", "carry": "+", "owner": "$", "lock": "@"}


def lock_text(tree, number="#"):
    """A lock as the server keeps it in an attribute or, with an empty 'number', in the file of the channels"""
    if tree is None:
        return ""

    kind = tree[0]

    if kind in ("and", "or"):
        text = lock_text(tree[1], number) + ("&" if kind == "and" else "|") + lock_text(tree[2], number)
    elif kind == "not":
        text = "!" + lock_text(tree[1], number)
    elif kind == "is":
        return f"({number}{tree[1]})" if number else str(tree[1])
    elif kind in LOCK_SIGNS:
        text = LOCK_SIGNS[kind] + number + str(tree[1])
    else:
        text = tree[1] + (":" if kind == "attr" else "/") + tree[2]

        if not number:
            return text + "\n"

    return f"({text})"


# ---------------------------------------------------------------- The game, before it is written

class Object:
    def __init__(self, number, kind, name):
        self.number, self.kind, self.name = number, kind, name
        self.location = self.zone = self.contents = self.exits = self.link = self.next = self.parent = -1
        self.owner, self.money = 1, 0
        self.flags, self.powers = [], []
        self.created = self.modified = None
        self.attributes = {}            # name: (owner or None, flags, text)

    def flag(self, name):
        if name not in self.flags:
            self.flags.append(name)

    def __str__(self):
        return f"#{self.number}"


class Game:
    def __init__(self, report):
        self.report = report
        self.objects = {}
        self.definitions = {}           # NAME: (number, name, flags)
        self.renamed = {}
        self.record_players = 0
        self.typed_quotas = False       # One quota for each type of object, as here
        self.control_flag = False       # The original game had CONTROL_OK
        self.reserved = {name.upper() for name in OUR_ATTRIBUTES} | OUR_ALIASES

    def name_attribute(self, name):
        """The name of an attribute of the players here: it must not be one of the server, nor too long, nor have other characters"""
        old = name.upper()

        if old in self.renamed:
            return self.renamed[old]

        new = unicodedata.normalize("NFKD", old).encode("ascii", "ignore").decode()
        new = re.sub(r"[^\w'?!`/.@#$^&~=+<>()%-]", "_", new, flags=re.A)

        if new in self.reserved or not re.match("[A-Z_]", new):
            new = "IMPORTED_" + new

        taken = set(self.renamed.values())
        base, n = new[:MAX_ATTR_NAME], 1

        while base in taken:
            n += 1
            base = new[:MAX_ATTR_NAME - 1 - len(str(n))] + f"_{n}"

        if base != old:
            self.report.add("Attributes renamed, because the server has one of this name, or the name is too long or has forbidden characters. Their softcode must be corrected",
                            f"{old} -> {base}")

        self.renamed[old] = base
        return base

    def define(self, name, number=None, flags=()):
        """Give a number to an attribute of the players"""
        key = name.upper()

        if key not in self.definitions:
            used = {n for n, _, _ in self.definitions.values()}
            number = number if number is not None and number >= FIRST_USER_ATTR and number not in used else max(used | {FIRST_USER_ATTR - 1}) + 1
            self.definitions[key] = (number, name, [f for f in flags if f])

    def put(self, obj, name, text, flags=(), owner=None):
        """Add an attribute to an object, whose name is already the one of here"""
        text = unicodedata.normalize("NFC", text).replace("\0", "")
        size = len(text.encode("utf-8", "surrogatepass"))

        if size > MAX_TEXT:
            text = text.encode("utf-8", "ignore")[:MAX_TEXT].decode("utf-8", "ignore")
            self.report.add(f"Attributes cut, because they are longer than {MAX_TEXT} bytes", f"{obj}/{name}")

        if not text:
            return

        if not name.startswith("*") and name.upper() not in self.reserved:
            self.define(name)

        obj.attributes[name.upper()] = (name, owner if owner not in (None, obj.owner) else None, sorted(set(flags)), text)

    def finish(self):
        """What must be true for the server, whatever the original game was"""
        players = {n for n, o in self.objects.items() if o.kind == "player"}

        if 0 not in self.objects or 1 not in players:
            raise ImportFailure("the object #0 or the player #1 is missing: is the file complete?")

        for obj in self.objects.values():
            if obj.owner not in players:
                self.report.add("Objects without a valid owner: they are now to #1", str(obj))
                obj.owner = 1

            for field in ("location", "zone", "contents", "exits", "link", "next", "parent"):
                value = getattr(obj, field)

                if value >= 0 and value not in self.objects:
                    self.report.add("Links to objects that do not exist, removed", f"{obj} {field} #{value}")
                    setattr(obj, field, -1)

            for key, (name, owner, flags, text) in list(obj.attributes.items()):
                if owner is not None and owner not in players:
                    obj.attributes[key] = (name, None, flags, text)

            password = obj.attributes.get("*PASSWORD")

            if obj.kind == "player" and not password:
                self.report.add("PLAYERS WITHOUT A PASSWORD: anybody can connect to them. Give them one, or destroy them, before you open the game", f"{obj.name} ({obj})")
            elif password and password[3] != "*" and not known_password(password[3]):
                self.report.add("Players whose password has a form that the server cannot check: give them a new one with @newpassword", f"{obj.name} ({obj})")

        self.zones()
        self.quotas()

    def zones(self):
        zoned = [] if self.control_flag else [o for o in self.objects.values() if o.zone >= 0 and o.kind != "player"]

        for obj in zoned:
            obj.flag("CONTROL_OK")

        if zoned:
            self.report.add("Zones: who passes the ControlLock of a zone controls its objects that are CONTROL_OK. The locks and the flags are set. See 'help zones'")

    def quotas(self):
        for obj in self.objects.values():
            for name in ("QUOTA", "RQUOTA"):
                if name in obj.attributes and obj.kind == "player" and not self.typed_quotas:
                    old = obj.attributes[name]
                    value = re.match(r"-?\d+", old[3])
                    obj.attributes[name] = (old[0], None, old[2], " ".join([value.group(0) if value else "0"] * 5))


def known_password(stored):
    """Can the server check it? See test_pass() in player_main.c"""
    return bool(re.match(r"\$(1|2[abxy]|5|6|7|y|gy|SHA1)\$|[12]:\w+:[0-9A-Za-z]+:\d+", stored) or re.fullmatch(r"[./0-9A-Za-z]{13}", stored))


def parse_date(text):
    """A date as TinyMUX writes it, in the time zone of this computer, as a number of seconds"""
    found = re.match(r"\w{3} (\w{3}) +(\d+) (\d+):(\d+):(\d+)(?:\.\d+)? (\d{4})", text)

    if not found or found.group(1) not in MONTHS:
        return None

    try:
        return int(time.mktime((int(found.group(6)), MONTHS.index(found.group(1)) + 1, *map(int, found.group(2, 3, 4, 5)), 0, 0, -1)))
    except (OverflowError, ValueError):
        return None


MONTHS = "Jan Feb Mar Apr May Jun Jul Aug Sep Oct Nov Dec".split()


# ---------------------------------------------------------------- Reading

class Reader:
    """The lines and the texts of an old file"""

    ESCAPES = {ord("n"): b"\n", ord("r"): b"\r", ord("t"): b"\t", ord("e"): b"\x1b"}

    def __init__(self, path):
        with open(path, "rb") as f:
            self.data = f.read()

        if self.data[:2] == b"\x1f\x8b":
            self.data = gzip.decompress(self.data)

        self.path, self.i = path, 0

    def fail(self, message="unexpected content"):
        raise ImportFailure(f"{self.path}, line {self.data.count(10, 0, self.i) + 1}: {message}")

    def end(self):
        return self.i >= len(self.data)

    def peek(self, size=1):
        return self.data[self.i:self.i + size]

    def line(self):
        end = self.data.find(b"\n", self.i)

        if end < 0:
            self.fail("the file is not complete")

        found = self.data[self.i:end]
        self.i = end + 1
        return found.rstrip(b"\r")

    def number(self):
        found = self.line()

        try:
            return int(found)
        except ValueError:
            self.i -= 1
            self.fail(f"a number was expected, not {to_text(found[:40])!r}")

    def string(self, escapes=True):
        """A text between quotes, which can have several lines, or one line without quotes"""
        if self.peek() != b'"':
            return self.line()

        self.i += 1
        parts = []

        while True:
            found = re.compile(rb'["\\]').search(self.data, self.i)

            if not found:
                self.fail("the file is not complete")

            parts.append(self.data[self.i:found.start()])
            self.i = found.end()

            if found.group(0) == b'"':
                break

            c = self.peek()
            parts.append(self.ESCAPES.get(c[0], c) if escapes and c else c)
            self.i += 1

        self.line()
        return b"".join(parts)

    def raw_string(self):
        """A text of the oldest formats: it ends at the first newline without a return before it"""
        found = re.compile(rb"(?<!\r)\n").search(self.data, self.i)

        if not found:
            self.fail("the file is not complete")

        data = self.data[self.i:found.start()]
        self.i = found.end()
        return data


# ---------------------------------------------------------------- TinyMUX

class MuxReader:
    def __init__(self, reader, game):
        self.reader, self.game, self.report = reader, game, game.report
        self.names = {}                 # number: name here
        self.same = pairs(MUX_SAME, True)
        self.other = pairs(MUX_OTHER, True)
        self.zone_locks = set()

    def text(self, data):
        text = to_text(data)
        return mux_colors(text) if self.version >= 3 else text

    def read(self):
        reader = self.reader
        header = int(reader.line()[2:])
        self.version, flags = header & 0xFF, header & ~0xFF
        mux_colors.version = self.version

        if not 1 <= self.version <= 5:
            raise ImportFailure(f"version {self.version} of the format of TinyMUX is not known")

        self.lock_in_header, self.money_in_header = not flags & 0x1000, not flags & 0x8000

        while True:
            c = reader.peek()

            if c in (b"+", b"-"):
                self.header_line()
            elif c == b"!":
                self.read_object()
            elif c == b"*":
                break
            else:
                reader.fail()

        self.finish()

    def header_line(self):
        reader = self.reader
        line = reader.line()

        if line[:2] == b"+A":
            flags, name = to_text(reader.string()).split(":", 1)
            number = int(line[2:])
            self.names[number] = self.game.name_attribute(name)
            self.game.define(self.names[number], number, self.attr_flags(int(flags), name))
        elif line[:2] == b"-R":
            self.game.record_players = int(line[2:])

    def attr_flags(self, value, name):
        known = pairs(ATTR_FLAGS, True)

        for bit, lost in ((0x100000, "NOEVAL"),):
            if value & bit:
                self.report.add(f"Attributes with the flag {lost}, which does not exist here", name)

        return [known[bit] for bit in known if value & bit]

    def read_object(self):
        reader = self.reader
        number = int(reader.line()[1:])
        name = unicodedata.normalize("NFC", self.text(reader.string()))
        location, zone, contents, exits, link, following = (reader.number() for _ in range(6))
        lock = reader.line() if self.lock_in_header else b""
        owner, parent = reader.number(), reader.number()
        money = reader.number() if self.money_in_header else 0
        flags = [reader.number() & 0xFFFFFFFF for _ in range(3)]
        powers = [reader.number() & 0xFFFFFFFF for _ in range(2)]
        kind = TYPES.get(flags[0] & 7)
        obj = Object(number, kind, name)
        obj.location, obj.zone, obj.contents, obj.exits, obj.link, obj.next = location, zone, contents, exits, link, following
        obj.owner, obj.parent, obj.money = owner, parent, money

        if kind:
            self.game.objects[number] = obj
            self.set_flags(obj, flags, powers)

        if lock:
            self.game.put(obj, "DefaultLock", re.sub(r"(?<![\w:/])(\d+)(?=[)&|]|$)", r"#\1", to_text(lock)))

        while reader.peek() == b">":
            attribute = int(reader.line()[1:])
            data = reader.string()

            if kind:
                self.attribute(obj, attribute, data)

        if reader.line() != b"<":
            reader.i -= 1
            reader.fail()

    def set_flags(self, obj, flags, powers):
        for word, names in zip(flags, (WORD1, WORD2, WORD3)):
            known = pairs(names, True)

            for bit in known:
                if word & bit:
                    obj.flag(known[bit])

        unknown = pairs(MUX_UNKNOWN, True)

        for index in range(3):
            left = flags[index] & ~MUX_SILENT[index] & ~sum(pairs((WORD1, WORD2, WORD3)[index], True)) & ~(7 if index == 0 else 0)

            for bit in (1 << i for i in range(32)):
                if left & bit:
                    self.report.add("Flags without equivalent, removed: " + (unknown.get(bit, hex(bit)) if index == 2 else f"word {index + 1}, {bit:#x}"), str(obj))

        # TinyMUX looks for commands on all the objects without NO_COMMAND
        if not flags[1] & 0x2000 and obj.kind != "exit":
            obj.flag("COMMANDS")

        if obj.kind == "player" and "MONITOR" in obj.flags:
            obj.flag("WATCHER")

        known = pairs(MUX_POWERS, True)
        obj.powers = [known[bit] for bit in known if powers[0] & bit] + (["builder"] if powers[1] & 1 else [])

        for bit, name in MUX_LOST_POWERS.items():
            if powers[0] & bit:
                self.report.add(f"Power without equivalent, removed: {name}", str(obj))

    def attribute(self, obj, number, data):
        owner, flags = None, 0
        found = re.match(rb"\x01(-?\d+):(\d+):", data)

        if found:
            owner, flags, data = int(found.group(1)), int(found.group(2)), data[found.end():]

        text = self.text(data)

        if number == 218:
            obj.created = parse_date(text)
        elif number == 219:
            obj.modified = parse_date(text)
        elif number == 199 and re.sub("\x1b\\[[0-9;]*m", "", text) == obj.name and text.replace(RESET, "") == obj.name:
            pass                        # MONIKER: the name, without any color
        elif number in MUX_DROPPED:
            pass
        elif number == 30:              # LAST: the server has no fractions of a second
            self.game.put(obj, "Last", re.sub(r"(:\d\d)\.\d+", r"\1", text))
        elif number in MUX_LOCKS:
            self.report.add(f"Locks without equivalent, removed: {self.other[number]}", str(obj))
        elif number >= FIRST_USER_ATTR or number not in self.same and number not in MUX_MOVED:
            name = self.names.get(number)

            if number >= FIRST_USER_ATTR and not name:
                self.report.add("Attributes without a name, removed", f"{obj}/{number}")
                return

            if not name:
                original = self.other.get(number, f"MUX_ATTRIBUTE_{number}")
                name = self.game.name_attribute(original)
                self.report.add("Attributes of TinyMUX that do nothing here. They are kept as attributes of the players", f"{obj}/{name}")

            self.game.put(obj, name, self.softcode(text), self.attr_flags(flags, f"{obj}/{name}"), owner)
        else:
            name = self.same.get(number) or MUX_MOVED[number]
            self.game.put(obj, name, text if name[0] == "*" else self.softcode(text), self.attr_flags(flags, f"{obj}/{name}"), owner)

    @staticmethod
    def softcode(text):
        """%c is a color in TinyMUX, and the last command here. With a capital letter, %X<navy> is the background"""
        return re.sub(r"(?s)(\\.|%%|%[qvwi=].)|%([CX])(?=<)|%[cC]", lambda m: m.group(1) or ("%x/" if m.group(2) else "%x"), text)

    def finish(self):
        objects = self.game.objects

        for zone in {o.zone for o in objects.values() if o.zone in objects}:
            found = objects[zone].attributes.get("ENTERLOCK")

            if found and "CONTROLLOCK" not in objects[zone].attributes:
                self.game.put(objects[zone], "ControlLock", found[3])


# ---------------------------------------------------------------- RhostMUSH

class RhostReader(MuxReader):
    """The format of TinyMUSH 2, with more words of flags. The texts have no quotes: they end at the first newline without a return before it"""

    HEADER = 0x12200                    # Extended flags, parent and link: all the files of RhostMUSH have them
    DEEPEST_LOCK = 200

    def __init__(self, reader, game):
        super().__init__(reader, game)
        self.same = {k: v for k, v in self.same.items() if k <= 125 and k not in (96, 99)}
        self.same.update(pairs(RHOST_MOVED, True))
        self.other = pairs(RHOST_OTHER, True)
        self.locks = pairs(RHOST_LOCKS, True)
        self.zone_masters = {}          # number: its ZoneWizLock, or None
        self.closed = set()             # Players who cannot connect

    def text(self, data):
        return to_text(data)

    def read(self):
        reader = self.reader
        header = int(reader.line()[2:])

        if header & self.HEADER != self.HEADER or header & 0x400:
            raise ImportFailure("this file does not have all the fields of a game of RhostMUSH")

        self.has_name, self.has_zone, self.has_lock, self.has_money = not header & 0x800, header & 0x100, not header & 0x1000, not header & 0x8000

        while True:
            c = reader.peek()

            if c == b"+":
                line = reader.line()

                if line[:2] == b"+A":
                    flags, name = to_text(reader.raw_string()).split(":", 1)
                    self.names[int(line[2:])] = self.game.name_attribute(name)
                    self.game.define(self.names[int(line[2:])], int(line[2:]), self.attr_flags(int(flags), name))
            elif c == b"!":
                self.read_object()
            elif c == b"*":
                break
            else:
                reader.fail()

        self.finish()

    def attr_flags(self, value, name):
        for bit, lost in pairs(RHOST_LOST_ATTR_FLAGS, True).items():
            if value & bit:
                self.report.add(f"Attributes with the flag {lost}, which does not exist here", name)

        return sorted({flag for bit, flag in pairs(RHOST_ATTR_FLAGS, True).items() if value & bit})

    def lock(self, depth=0):
        """The default lock, as a tree. The conditions on an attribute end with a newline"""
        reader = self.reader

        if depth > self.DEEPEST_LOCK:
            reader.fail("a lock is too long")

        if reader.peek() == b"\n":
            return None

        if reader.peek() != b"(":
            return self.condition()

        reader.i += 1
        sign = {b"!": "not", b"=": "same", b"+": "carry", b"$": "owner", b"@": "lock"}.get(reader.peek())

        if sign:
            reader.i += 1

        tree = self.lock(depth + 1)
        self.skip_newline()

        if sign == "not":
            tree = ("not", tree)
        elif sign:
            if not tree or tree[0] != "is":
                reader.fail("a lock has an object that is not a number")

            tree = (sign, tree[1])
        else:
            kind = {b"&": "and", b"|": "or"}.get(reader.peek())

            if not kind:
                reader.fail("a lock was expected")

            reader.i += 1
            tree = (kind, tree, self.lock(depth + 1))
            self.skip_newline()

        if reader.peek() != b")":
            reader.fail("a lock is not complete")

        reader.i += 1
        return tree

    def condition(self):
        """An object, or a condition on an attribute"""
        reader = self.reader
        found = re.compile(rb"(\d+)(?:([:/])([^\n]*)\n)?|(\w[^\n:/]*)([:/])([^\n]*)\n").match(reader.data, reader.i)

        if not found:
            reader.fail("a lock was expected")

        reader.i = found.end()
        number, sign, value = found.group(1), found.group(2) or found.group(5), found.group(3) if found.group(1) else found.group(6)

        if not sign:
            return ("is", int(number))

        name = self.attribute_name(int(number)) if number else to_text(found.group(4))

        if not name:
            reader.fail("a lock has an attribute without a name")

        # In parentheses, the last one can be on the same line
        return ("attr" if sign == b":" else "eval", name, to_text(value))

    def skip_newline(self):
        if self.reader.peek() == b"\n":
            self.reader.i += 1

    def attribute_name(self, number):
        return self.names.get(number) or self.same.get(number) or self.other.get(number)

    def read_object(self):
        reader = self.reader
        number = int(reader.line()[1:])
        name = unicodedata.normalize("NFC", self.text(reader.raw_string())) if self.has_name else ""
        location = reader.number()
        zone = reader.number() if self.has_zone else -1
        contents, exits, link, following = (reader.number() for _ in range(4))
        lock = None

        if self.has_lock:
            lock = self.lock()
            reader.line()

        owner, parent = reader.number(), reader.number()
        money = reader.number() if self.has_money else 0
        flags = [reader.number() & 0xFFFFFFFF for _ in range(4)]
        toggles = [reader.number() & 0xFFFFFFFF for _ in range(8)]
        zones = []

        while True:
            found = reader.number()

            if found == -1:
                break

            zones.append(found)

        # RECOVER: an object that was destroyed, and that a wizard could still bring back
        kind = None if flags[0] & 0x4000 or flags[1] & 0x400000 else TYPES.get(flags[0] & 7)
        obj = Object(number, kind, name)
        obj.location, obj.contents, obj.exits, obj.link, obj.next = location, contents, exits, link, following
        obj.owner, obj.parent, obj.money = owner, parent, money

        if kind:
            self.game.objects[number] = obj
            self.set_flags(obj, flags, toggles)

            # The list of a zone master is that of its objects
            if flags[2] & 0x20:
                self.zone_masters[number] = None
            else:
                obj.zone = zones[0] if zones else zone

                if len(zones) > 1:
                    self.report.add("Objects in several zones: they only keep the first one", str(obj))

            if lock:
                self.game.put(obj, "DefaultLock", lock_text(lock))
        elif TYPES.get(flags[0] & 7):
            self.report.add("Destroyed objects, which the game kept to bring them back: they are not imported", f"{name} (#{number})")

        while reader.peek() == b">":
            attribute = int(reader.line()[1:])
            data = reader.raw_string()

            if kind:
                self.attribute(obj, attribute, data)

        if reader.line() != b"<":
            reader.i -= 1
            reader.fail()

    def set_flags(self, obj, flags, toggles):
        for word, names, lost in zip(flags, RHOST_WORDS, RHOST_LOST):
            for bit, name in pairs(names.split(), True).items():
                if word & bit:
                    obj.flag(name)

            for bit, name in pairs(lost.split(), True).items():
                if word & bit:
                    self.report.add(f"Flags without equivalent, removed: {name}", str(obj))

        if flags[2] & 1 and obj.kind == "player":
            self.closed.add(obj.number)
            self.report.add("Players who could not connect (NOCONNECT): they have no password that works. @newpassword opens them", f"{obj.name} ({obj})")

        if flags[1] & 0x100:
            self.report.add("Councilors: they are now ROYALTY, which sees everything but controls nothing", f"{obj.name} ({obj})")

        if flags[1] & 0x20000000:
            self.report.add("Architects: they are now STAFF, with the power to build", f"{obj.name} ({obj})")

        # RhostMUSH looks for commands on all the objects without NO_COMMAND
        if not flags[2] & 0x8000 and obj.kind != "exit":
            obj.flag("COMMANDS")

        if obj.kind == "player" and "MONITOR" in obj.flags:
            obj.flag("WATCHER")

        if toggles[0] & 0x100:          # CPUTIME
            obj.flag("COST")

        if toggles[1] & 0x8000 and obj.kind == "exit":
            obj.location = -2           # VARIABLE: the attribute Exitto tells where it leads

        powers = {name for bit, name in ((0x100000, "free_money"), (0x200000, "guest"), (0x20000000, "builder")) if flags[1] & bit}

        for word, names, lost in zip(toggles[2:5], RHOST_POWERS, RHOST_LOST_POWERS):
            for shift, name in pairs(names.split(), True).items():
                if word >> shift & 3:
                    powers.add(name)

                if word >> shift & 3 in (1, 2):
                    self.report.add("Powers with a level of guildmaster or architect. Here they have no level: check that these objects should have them", f"{obj}/{name}")

            for shift, name in pairs(lost.split(), True).items():
                if word >> shift & 3:
                    self.report.add(f"Power without equivalent, removed: {name}", str(obj))

        obj.powers = sorted(powers)

        if any(toggles[5:8]):
            self.report.add("DEPOWERS: these objects had less rights than their rank or their owner. Nothing does it here: check what they can do", f"{obj.name} ({obj})")

    def attribute(self, obj, number, data):
        owner, flags = None, 0
        found = re.match(rb"\x01(-?\d+):(\d+):", data)

        if found:
            owner, flags, data = int(found.group(1)), int(found.group(2)), data[found.end():]

        text = self.text(data)

        if number == 228:
            obj.created = parse_date(text)
        elif number == 227:
            obj.modified = parse_date(text)
        elif number == 188:
            self.zone_masters[obj.number] = text
        elif number in self.locks:
            self.report.add(f"Locks without equivalent, removed: {self.locks[number]}", str(obj))
        elif number in self.names and number >= FIRST_USER_ATTR:
            self.game.put(obj, self.names[number], self.softcode(text), self.attr_flags(flags, f"{obj}/{self.names[number]}"), owner)
        elif number in self.same:
            name = self.same[number]
            self.game.put(obj, name, text if name[0] == "*" else self.softcode(text), self.attr_flags(flags, f"{obj}/{name}"), owner)
        elif number in self.other:
            name = self.game.name_attribute(self.other[number])
            self.report.add("Attributes of RhostMUSH that do nothing here. They are kept as attributes of the players", f"{obj}/{name}")
            self.game.put(obj, name, self.softcode(text), self.attr_flags(flags, f"{obj}/{name}"), owner)
        elif FIRST_USER_ATTR <= number < 2100000000:
            self.report.add("Attributes without a name, removed", f"{obj}/{number}")

    @staticmethod
    def softcode(text):
        """The color is %c or %x, and the other one is the last command: it depends on how the game was built. Before the letter of a color, it is a color"""
        text = re.sub(r"(?s)(\\.|%%|%[qviw=].)|%([CX])(?=<)|%[cC](?=[xrgybmcwnhufiXRGYBMCW<])", lambda m: m.group(1) or ("%x/" if m.group(2) else "%x"), text)
        text = re.sub(r"(?s)(\\.|%%|%[qviw=].)|%[cCxX](#[0-9A-Fa-f]{6})", lambda m: m.group(1) or f"%x<{m.group(2)}>", text)
        return re.sub(r"(?s)(\\.|%%|%[qviw=].)|%[cCxX]0([xX])([0-9A-Fa-f]{2})", lambda m: m.group(1) or f"%x{'/' if m.group(2) == 'X' else ''}<{int(m.group(3), 16)}>", text)

    def finish(self):
        for number in self.closed:
            self.game.put(self.game.objects[number], "*Password", "*")  # The server never accepts it

        for number, lock in self.zone_masters.items():
            if lock and number in self.game.objects and "CONTROLLOCK" not in self.game.objects[number].attributes:
                self.game.put(self.game.objects[number], "ControlLock", lock)


# ---------------------------------------------------------------- TinyMUSH 2 and TinyMUX 1

class OldReader(RhostReader):
    """The format from which ours comes. The server read these files itself until v4.0.0.1611: the result is the same, but here the softcode is converted"""

    def __init__(self, reader, game):
        super().__init__(reader, game)
        self.same = pairs(MUX_SAME, True)
        self.other = pairs(MUX_OTHER, True)

    def read(self):
        reader = self.reader
        line = reader.line()
        self.letter, header = to_text(line[1:2]), int(line[2:])
        self.version = mux_colors.version = header & 0xFF

        if self.letter == "X" and self.version > 2:
            raise ImportFailure("this file is from TinyMUX 2: do not use --tinymux1")

        if header & 0x400:
            raise ImportFailure("this file does not have the attributes of the objects. Write a complete one with the old server")

        mux = self.letter == "X"
        self.has_name, self.has_zone, self.has_link, self.has_lock = not header & 0x800, header & 0x100, header & 0x200, not header & 0x1000
        self.has_parent, self.has_money = header & 0x2000, not header & 0x8000
        self.flag_words = 1 + bool(header & 0x10000) + bool(mux and header & 0x40000)
        self.has_powers, self.has_quotes, self.has_visual = mux and header & 0x20000, mux and header & 0x80000, header & 0x400000
        self.dates = 2 * bool(header & 0x200000) + bool(header & 0x800000)
        self.game.typed_quotas, self.game.control_flag = bool(header & 0x100000), not mux

        if not mux:
            self.same = {**{k: v for k, v in self.same.items() if k <= 212}, **OLD_MOVED}

        while True:
            c = reader.peek()

            if c in (b"+", b"-"):
                self.header_line()
            elif c == b"!":
                self.read_object()
            elif c == b"*":
                break
            else:
                reader.fail()

        self.finish()

    def string(self):
        return self.reader.string() if self.has_quotes else self.reader.raw_string()

    def header_line(self):
        line = self.reader.line()

        if line[:2] == b"-R":
            self.game.record_players = int(line[2:])
        elif line[:2] == b"+A":
            flags, name = re.fullmatch(r"(?s)(?:(\d+):)?(.*)", to_text(self.string())).groups()
            number, flags = int(line[2:]), int(flags) if flags else None

            # Before, everybody could see an attribute that did not have this flag
            if flags is not None and not self.has_visual:
                flags = flags & ~0x1 if flags & 0x1 else flags | 0x800

            self.names[number] = self.game.name_attribute(name)
            self.game.define(self.names[number], number, self.attr_flags(flags or 0, name))

    def attr_flags(self, value, name):
        return MuxReader.attr_flags(self, value & ~0x100000, name)

    def condition(self):
        reader = self.reader

        # A lock that nobody uses anymore
        if reader.peek() == b"-":
            reader.line()
            reader.i -= 1
            return None

        found = re.compile(rb'(\d+)(?![\w:/])|(?:"([^"\n]+)"|(\w[^\n:/]*))([:/])(?:"([^"\n]*)"|([^\n()&|]*))').match(reader.data, reader.i)

        if not found:
            reader.fail("a lock was expected")

        reader.i = found.end()

        if found.group(1):
            return ("is", int(found.group(1)))

        name = to_text(found.group(2) or found.group(3))
        name = self.attribute_name(int(name)) if name.isdigit() else self.game.renamed.get(name.upper(), name)

        if not name:
            reader.fail("a lock has an attribute without a name")

        return ("attr" if found.group(4) == b":" else "eval", name, to_text(found.group(5) or found.group(6) or b""))

    def read_object(self):
        reader = self.reader
        number = int(reader.line()[1:])
        name = unicodedata.normalize("NFC", self.text(self.string())) if self.has_name else ""
        obj = Object(number, None, name)
        obj.location = reader.number()
        obj.zone = reader.number() if self.has_zone else -1
        obj.contents, obj.exits = reader.number(), reader.number()
        obj.link = reader.number() if self.has_link else -1
        obj.next = reader.number()
        lock = None

        if self.has_lock:
            lock = self.lock()

            if reader.line():
                reader.fail("a lock is not complete")

            self.skip_newline()

        obj.owner = reader.number()
        obj.parent = reader.number() if self.has_parent else -1
        obj.money = reader.number() if self.has_money else 0
        flags = [reader.number() & 0xFFFFFFFF for _ in range(self.flag_words)] + [0] * (3 - self.flag_words)
        powers = [reader.number() & 0xFFFFFFFF for _ in range(2)] if self.has_powers else [0, 0]
        dates = [reader.number() for _ in range(self.dates)]
        obj.kind = TYPES.get(flags[0] & 7)

        if self.dates > 1:
            obj.modified = dates[1]

        if self.dates in (1, 3):
            obj.created = dates[-1]

        if obj.kind:
            self.game.objects[number] = obj
            MuxReader.set_flags(self, obj, flags, powers) if self.letter == "X" else self.set_flags(obj, flags, powers)

            if lock:
                self.game.put(obj, "DefaultLock", lock_text(lock))

        while reader.peek() in (b">", b"\n"):
            line = reader.line()

            if line:
                data = self.string()

                if obj.kind:
                    self.attribute(obj, int(line[1:]), data)

        if reader.line() != b"<":
            reader.i -= 1
            reader.fail()

    def set_flags(self, obj, flags, powers):
        for index, names in enumerate((OLD_WORD1, OLD_WORD2)):
            known = pairs(names, True)

            for bit in known:
                if flags[index] & bit:
                    obj.flag(known[bit])

            left = flags[index] & ~sum(known) & ~(OLD_SILENT if index else 0x400007)

            for bit in (1 << i for i in range(32)):
                if left & bit:
                    self.report.add(f"Flags without equivalent, removed: word {index + 1}, {bit:#x}", str(obj))

        # The flag was BUILDER
        obj.powers = ["builder"] if flags[1] & 0x20000000 else []

    def attribute(self, obj, number, data):
        if number == 43 and not self.has_name:
            obj.name = unicodedata.normalize("NFC", self.text(data))
        elif number == 25 and not self.has_money:
            obj.money = int(data) if re.fullmatch(rb"-?\d+", data) else 0
        elif self.letter == "X":
            MuxReader.attribute(self, obj, number, data)
        elif number not in OLD_DROPPED and number > 0:
            if number < FIRST_USER_ATTR and number not in self.same and number not in self.names:
                self.names[number] = self.game.name_attribute(f"TINYMUSH2_ATTRIBUTE_{number}")
                self.report.add("Attributes of the old server that do nothing here. They are kept as attributes of the players", f"{obj}/{self.names[number]}")

            self.old_attribute(obj, number, data)

    def old_attribute(self, obj, number, data):
        owner, flags, name = None, 0, self.same.get(number) or self.names.get(number)
        found = re.match(rb"\x01(-?\d+):(\d+):", data)

        if not name:
            self.report.add("Attributes without a name, removed", f"{obj}/{number}")
            return

        if found:
            owner, flags, data = int(found.group(1)), int(found.group(2)), data[found.end():]

        text = self.text(data)
        self.game.put(obj, name, text if name[0] == "*" else self.softcode(text), self.attr_flags(flags, f"{obj}/{name}"), owner)

    def softcode(self, text):
        """The functions that changed their name. '(s)' is the end of a word, not the argument of a function"""
        def rename(found):
            new = names[found.group(1).lower()]
            self.report.add("Functions renamed in the softcode, because those that have their name now do something else", f"{found.group(1).lower()}() -> {new}()")
            return new + "("

        names = OLD_FUNCTIONS[self.letter]
        text = MuxReader.softcode(text) if self.letter == "X" else text
        return re.sub(rf"(?i)(?<![\w.$&+/@#'~-])({'|'.join(names)})\((?!e?s\))", rename, text)

    def finish(self):
        if self.letter == "X":
            MuxReader.finish(self)

        for obj in self.game.objects.values():
            for name, quota in (("Quota", "1"), ("Rquota", "0")):
                if obj.kind == "player" and not self.game.typed_quotas and name.upper() not in obj.attributes:
                    self.game.put(obj, name, quota)


# ---------------------------------------------------------------- PennMUSH

class PennReader:
    def __init__(self, reader, game):
        self.reader, self.game, self.report = reader, game, game.report
        self.attributes = {k: v for k, v in pairs(PENN_ATTRIBUTES).items()}
        self.names = {name.upper(): name for name in OUR_ATTRIBUTES}
        self.names["*PASSWORD"] = "*Password"
        self.defaults = {}              # Flags of the attributes of PennMUSH: the server has its own

    def text(self, data):
        return penn_colors(to_text(data), self.report)

    def label(self, expected=None):
        """The name and the value of a line, as bytes"""
        reader = self.reader
        start = reader.i
        found = re.compile(rb" *([\w|-]+) ").match(reader.data, reader.i)

        if not found:
            reader.fail()

        name = to_text(found.group(1))
        reader.i = found.end()
        value = reader.string(escapes=False)

        if expected and name != expected:
            reader.i = start
            reader.fail(f"'{expected}' was expected, not '{name}'")

        return name, value

    def value(self, name):
        return self.label(name)[1]

    def number(self, name):
        found = self.value(name).lstrip(b"#")

        try:
            return int(found)
        except ValueError:
            self.reader.fail(f"a number was expected for '{name}'")

    def next_label(self):
        found = re.compile(rb" *([\w|-]+) ").match(self.reader.data, self.reader.i)
        return to_text(found.group(1)) if found else None

    def read(self):
        reader = self.reader
        flags = (int(reader.line()[2:]) - 2) // 256 - 5

        if not flags & 0x100000:
            raise ImportFailure("this file is in the format of PennMUSH before 1.7.7: load it once with a more recent PennMUSH, which writes it again")

        while reader.peek() != b"*":
            c = reader.peek()

            if c == b"!":
                self.read_object()
            elif reader.peek(16) == b"+ATTRIBUTES LIST":
                reader.line()

                for _ in range(self.number("attrcount")):
                    name, flags = to_text(self.value("name")), to_text(self.value("flags"))
                    self.defaults[name.upper()] = set(flags.split())
                    self.label("creator"), self.label("data")
            elif c in (b"+", b"~"):
                reader.line()
            else:
                self.label()            # The lists of flags and powers, that the objects name again

        self.finish()

    def read_object(self):
        number = int(self.reader.line()[1:])
        fields = {"lockcount": 0}
        locks = []

        while True:
            name = self.next_label()

            if name == "attrcount":
                break

            if name == "lockcount":
                for _ in range(self.number(name)):
                    locks.append((to_text(self.value("type")), self.number("creator"), to_text(self.value("flags")), self.number("derefs"), to_text(self.value("key"))))
            else:
                name, value = self.label()
                fields[name] = value

        def ref(name):
            return int(fields.get(name, b"-1").lstrip(b"#"))

        kind = PENN_TYPES.get(ref("type"))
        obj = Object(number, kind, unicodedata.normalize("NFC", self.text(fields.get("name", b""))))
        obj.location, obj.contents, obj.exits, obj.next = ref("location"), ref("contents"), ref("exits"), ref("next")
        obj.parent, obj.owner, obj.zone = ref("parent"), ref("owner"), ref("zone")
        obj.money = int(fields.get("pennies", 0))

        if kind in ("thing", "player"):
            obj.link, obj.exits = obj.exits, -1

        obj.created = int(fields["created"]) if "created" in fields else None
        obj.modified = int(fields["modified"]) if "modified" in fields else None

        if kind:
            self.game.objects[number] = obj
            self.set_flags(obj, to_text(fields.get("flags", b"")).split(), to_text(fields.get("powers", b"")).split())

        for _ in range(self.number("attrcount")):
            name = to_text(self.value("name")).upper()
            owner, flags, _, text = self.number("owner"), to_text(self.value("flags")).split(), self.number("derefs"), self.value("value")

            if kind:
                self.attribute(obj, name, owner, flags, self.text(text))

        if kind:
            for lock in locks:
                self.lock(obj, *lock)

    def set_flags(self, obj, flags, powers):
        known = pairs(PENN_FLAGS)

        for name in flags:
            if name.upper() in known:
                obj.flag(known[name.upper()])
            elif name.upper() not in PENN_SILENT_FLAGS:
                self.report.add(f"Flags without equivalent, removed: {name}", str(obj))

        if "NO_COMMAND" not in flags and obj.kind != "exit":
            obj.flag("COMMANDS")

        if obj.kind == "player" and "MONITOR" in obj.flags:
            obj.flag("WATCHER")

        known = pairs(PENN_POWERS)

        for name in powers:
            if name.upper() in known:
                obj.powers.append(known[name.upper()].lower())
            else:
                self.report.add(f"Power without equivalent, removed: {name}", str(obj))

    def attribute_name(self, name):
        """The name here of an attribute of PennMUSH"""
        name = name.upper()

        if re.fullmatch("V[A-Z]", name):
            return "V" + name[1].lower()

        return self.names[self.attributes[name]] if name in self.attributes else self.game.name_attribute(name)

    def attribute(self, obj, name, owner, flags, text):
        if name in PENN_DROPPED or name in ("LASTIP", "LASTSITE") and text == "None":
            return

        # An object that is not an exit can have a DESTINATION for its softcode
        ours = self.game.name_attribute(name) if name == "DESTINATION" and obj.kind != "exit" else self.attribute_name(name)

        if name == "ALIAS" and obj.kind == "exit":
            obj.name += ";" + text
            return

        known = pairs(PENN_ATTR_FLAGS)
        kept = []

        for flag in flags:
            if flag in known:
                if name not in self.attributes or flag not in self.defaults.get(name, {"no_command"}):
                    kept.append(known[flag])
            elif flag not in PENN_SILENT_ATTR_FLAGS:
                self.report.add(f"Flag of attributes without equivalent, removed: {flag}", f"{obj}/{ours}")

        # 'nearby' only shows the attribute to those who are there: nobody is safer than everybody
        if "nearby" in flags and name not in self.attributes and "visual" in kept:
            kept.remove("visual")
            self.report.add("Attributes with the flags visual and nearby: only their owner sees them now", f"{obj}/{ours}")

        if name == "RQUOTA":
            self.game.put(obj, "Rquota", text)
        elif ours == "*Password":
            self.game.put(obj, ours, re.sub(r"^\$P6H\$\$", "", text))
        else:
            self.game.put(obj, ours, text, kept, owner)

    def lock(self, obj, kind, creator, flags, derefs, key):
        ours = pairs(PENN_LOCKS).get(kind.upper())

        if not ours:
            name = self.game.name_attribute("LOCK_" + kind)
            self.game.put(obj, name, key)
            self.report.add("Types of locks without equivalent. Their text is kept in an attribute, but they do nothing", f"{obj}/{name}")
            return

        def evaluate(function):
            n = 1

            while f"IMPORT_LOCK_{n}" in obj.attributes:
                n += 1

            self.game.put(obj, f"IMPORT_LOCK_{n}", f"[{function}]")
            return f"IMPORT_LOCK_{n}"

        tree = convert_lock(key, self.lock_attribute, evaluate, self.report, f"{obj}/{ours} = {key}")

        if tree is not None:
            self.game.put(obj, ours, lock_text(tree))

        if ours == "SpeechLock":
            obj.flag("AUDITORIUM")

    def lock_attribute(self, name):
        ours = self.attribute_name(name)

        if ours.upper() not in self.game.reserved:
            self.game.define(ours)

        return ours

    def finish(self):
        owned = {}

        for obj in self.game.objects.values():
            owned[obj.owner] = owned.get(obj.owner, 0) + 1

        for obj in self.game.objects.values():
            left = obj.attributes.get("RQUOTA")

            if left and obj.kind == "player" and re.fullmatch(r"-?\d+", left[3]):
                self.game.put(obj, "Quota", str(int(left[3]) + owned.get(obj.number, 1) - 1))

        for name in ("NAMEFORMAT", "CONFORMAT", "EXITFORMAT"):
            for obj in self.game.objects.values():
                if name in obj.attributes and re.search("%[1-9]", obj.attributes[name][3]):
                    self.report.add("Formats that use arguments that the server does not give: compare with 'help @conformat' and 'help @nameformat'", f"{obj}/{name}")


def convert_lock(key, attribute, evaluate, report, place):
    """The tree of a lock of PennMUSH. A lock that cannot be translated lets nobody pass"""
    try:
        return LockParser(key, attribute, evaluate).parse()
    except LockFailure:
        report.add("Locks that could not be translated: they are closed for all but the wizards. Set them again", place)
        return NEVER


# ---------------------------------------------------------------- Channels

class Channel:
    def __init__(self, name):
        self.name, self.owner, self.flags, self.charge, self.collected, self.sent = name, 1, 0, 0, 0, 0
        self.description, self.header, self.locks = "", f"[{name}]", [None, None, None]


class Channels:
    FLAGS = {0x1: 0x40, 0x2: 0x80, 0x4: 0x100, 0x10: 0x200, 0x20: 0x400, 0x40: 0x800, 0x100: 0x20, 0x200: 0x10, 0x400: 0x1000}

    def __init__(self, reader, game):
        self.reader, self.game, self.report = reader, game, game.report
        self.channels, self.members = [], []        # members: player, channel, alias, title, listening
        self.names = {}

    def text(self, data):
        return mux_colors(to_text(data)) if self.mux else penn_colors(to_text(data), self.report)

    def add(self, name):
        plain = re.sub("\x1b\\[[0-9;]*m", "", name)
        new = plain.encode("ascii", "replace").decode().replace("?", "_").replace(" ", "_")[:20]
        n = 1

        while new.lower() in (c.name.lower() for c in self.channels):
            n += 1
            new = new[:20 - len(str(n))] + str(n)

        if new != name:
            self.report.add("Channels renamed", f"{plain} -> {new}")

        channel = Channel(new)
        self.names[name] = channel
        self.channels.append(channel)
        return channel

    def read(self, mux):
        self.mux = mux
        self.read_mux() if mux else self.read_penn()

    def read_mux(self):
        reader, aliases = self.reader, []
        line = reader.line()
        version = int(line[2:]) if line[:2] == b"+V" else 0
        line = reader.line() if version else line

        if line != b"*** Begin CHANNELS ***":
            reader.fail("this is not a file of channels of TinyMUX")

        for _ in range(reader.number()):
            player, count = map(int, reader.line().split())

            for _ in range(count):
                alias, name = self.text(reader.line()).split(" ", 1)
                aliases.append((player, alias, name))

        if reader.line() != b"*** Begin COMSYS ***":
            reader.fail()

        if reader.peek(2) == b"+V":
            version = int(reader.line()[2:])

        if not 1 <= version <= 5:
            reader.fail(f"unknown version of the channels: {version}")

        members = {}

        for _ in range(reader.number()):
            channel = self.add(self.text(reader.line()))

            if version >= 2:
                channel.header = self.text(reader.line())

            values = list(map(int, reader.line().split()))
            values = values[:1] + values[3:] if len(values) == 8 else values

            if len(values) != 6:
                reader.fail()

            kind, channel.charge, channel.owner, channel.collected, channel.sent, holder = values
            channel.flags = sum(ours for bit, ours in self.FLAGS.items() if kind & bit)
            self.from_object(channel, self.game.objects.get(holder))

            for _ in range(reader.number()):
                values = list(map(int, reader.line().split()))
                title = self.text(reader.line())
                members[values[0], channel.name] = (title[2:] if title[:2] == "t:" else title, values[1])

        for player, alias, name in aliases:
            if name in self.names and (player, self.names[name].name) in members:
                title, listening = members[player, self.names[name].name]
                self.members.append((player, self.names[name].name, alias, title, listening))

    def from_object(self, channel, holder):
        """TinyMUX keeps the locks and the description of a channel on an object"""
        if not holder:
            return

        for i, name in enumerate(("DEFAULTLOCK", "USELOCK", "ENTERLOCK")):
            if name in holder.attributes:
                channel.locks[i] = holder.attributes[name][3]

        if "DESC" in holder.attributes:
            channel.description = holder.attributes["DESC"][3]

    def read_penn(self):
        reader = self.reader
        penn = PennReader(reader, self.game)

        if reader.line()[:2] != b"+V":
            reader.fail("this is not a file of channels of PennMUSH")

        penn.value("savedtime")

        for _ in range(penn.number("channels")):
            channel = self.add(self.text(penn.value("name")))
            channel.description = self.text(penn.value("description"))
            flags, channel.owner, channel.charge = penn.number("flags"), penn.number("creator"), 0
            penn.value("cost")
            locks = {}

            while penn.next_label() != "users":
                name, value = penn.label()

                if name == "lock":
                    locks[to_text(value)] = to_text(penn.value("key"))

            self.penn_rights(channel, flags, locks)

            for _ in range(penn.number("users")):
                player, status, title = penn.number("dbref"), penn.number("flags"), self.text(penn.value("title"))
                self.members.append((player, channel.name, self.new_alias(player, channel.name), title, 0 if status & 0x4 else 1))

    def penn_rights(self, channel, flags, locks):
        """PennMUSH wants the flag and the lock, the server one of them"""
        def refuse(_):
            raise LockFailure

        def lock(name):
            return convert_lock(locks.get(name, ""), refuse, refuse, self.report, f"channel {channel.name}, {name} = {locks.get(name)}")

        join, speak = lock("join"), lock("speak")
        channel.flags = (0 if flags & 0x8 else 0x20) | (0x10 if lock("see") is None else 0)

        if flags & (0x4 | 0x10 | 0x20):
            self.report.add("Channels for the wizards, or turned off: they are closed to the others. Set their locks with @channel/lock", channel.name)
            join = speak = NEVER

        for bit, right in ((0x1, 0x40), (0x2, 0x200)):
            if flags & bit:
                channel.flags |= (right | right << 2 if join is None else 0) | (right << 1 if speak is None else 0)

        channel.locks = [lock_text(join, ""), lock_text(speak, ""), lock_text(join, "")]

    def new_alias(self, player, channel):
        """PennMUSH has no aliases: the first letters of the channel"""
        used = {alias for owner, _, alias, _, _ in self.members if owner == player}
        base = channel.lower()

        for size in range(min(3, len(base)), min(len(base), 9) + 1):
            if base[:size] not in used:
                return base[:size]

        return next(name for name in (base[:7] + str(n) for n in range(2, 1000)) if name not in used)

    def output(self):
        text = "+V4\n"

        for channel in self.channels:
            text += f"{quoted(channel.name)}\n" + "".join(f"{n}\n" for n in (channel.owner, channel.flags, channel.charge, channel.collected, channel.sent))
            text += f"{quoted(channel.description)}\n{quoted(channel.header)}\n"

            for lock in channel.locks:
                # In this file, the numbers of the objects have no '#', and none is alone between parentheses
                lock = re.sub(r"\((\d+)\)", r"\1", (lock or "").replace("#", ""))
                text += lock.rstrip("\n") + "\n-\n"

            text += "<\n"

        text += "+V1\n"

        for player, channel, alias, title, listening in self.members:
            if player in self.game.objects:
                text += f"{player}\n{quoted(channel)}\n{quoted(alias[:10])}\n{quoted(title)}\n{1 if listening else 0}\n<\n"

        return text + "*** END OF DUMP ***\n"


# ---------------------------------------------------------------- Mail

class Mail:
    SAFE = 0x10                         # A message that does not expire

    def __init__(self, reader, game):
        self.reader, self.game, self.report = reader, game, game.report
        self.messages, self.texts, self.lists = [], {}, []

    def text(self, data):
        return mux_colors(to_text(data)) if self.mux else penn_colors(to_text(data), self.report)

    def read(self, mux):
        self.mux = mux
        self.read_mux() if mux else self.read_penn()

    def read_mux(self):
        reader = self.reader
        line = reader.line()
        found = re.fullmatch(rb"\+(?:V([1-6])|1)", line)

        if not found:
            reader.fail("this version of the mail of TinyMUX is not known")

        # Until the version 3, each message has its text. +1 is an older format, that came from PennMUSH
        version = int(found.group(1) or 0)
        string = reader.string if version >= 5 else reader.raw_string

        if version >= 4 or not version:
            reader.number()

        while reader.peek() != b"*":
            to, sender = reader.number(), reader.number()
            number = reader.number() if version >= 4 else len(self.texts)
            recipients = self.text(string()) if version >= 3 else str(to)
            date, subject = self.text(string()), ""

            if not version:
                subject = self.text(string())

            if version < 4:
                self.texts[number] = self.text(string())

            if version >= 2:
                subject = self.text(string())

            self.messages.append((to, sender, number, recipients, date, subject or "No subject", reader.number()))

        reader.line()

        while version >= 4 and reader.peek() != b"+":
            number = reader.number()
            self.texts[number] = self.text(string())

        if version >= 4:
            reader.line()

        if not reader.end() and reader.line() == b"*** Begin MALIAS ***":
            for _ in range(reader.number()):
                owner, count = map(int, reader.line().split())
                name, description = self.text(reader.line())[2:], self.text(reader.line())[2:]
                self.lists.append((owner, name, description, [reader.number() for _ in range(count)]))

    def read_penn(self):
        reader = self.reader
        line = reader.line()
        flags = int(line[1:]) if line[:1] == b"+" else 0
        count = 0 if line[:1] == b"+" else int(line)

        if flags & 0x2:
            for _ in range(reader.number()):
                owner, name, description = reader.number(), self.text(reader.string(False)), self.text(reader.string(False))
                reader.number(), reader.number()
                self.lists.append((owner, name, description, [reader.number() for _ in range(reader.number())]))

            reader.string()

        if line[:1] == b"+":
            count = reader.number()

        for number in range(count):
            to, sender = reader.number(), reader.number()

            if flags & 0x8:
                reader.number()

            date = to_text(reader.string(False))
            subject = self.text(reader.string(False)) if flags & 0x1 else ""
            self.texts[number] = self.text(reader.string(False))
            self.messages.append((to, sender, number, str(to), date, subject or "(no subject)", reader.number() & ~0x30))

    def output(self):
        players = {n for n, o in self.game.objects.items() if o.kind == "player"}
        text = f"+V6\n{max(list(self.texts) + [0]) + 1}\n"
        dates = [parse_date(message[4]) for message in self.messages if not message[6] & self.SAFE]
        old = sum(1 for date in dates if date is not None and time.time() - date > MAIL_DAYS * 86400)

        if old:
            self.report.add(f"MAIL OLDER THAN {MAIL_DAYS} DAYS: {old} of the {len(self.messages)} messages. The server deletes them when it starts, unless you put "
                            "'mail_expiration -1' in the configuration BEFORE you load the game")

        for to, sender, number, recipients, date, subject, status in self.messages:
            if to in players and number in self.texts:
                text += f"{to}\n{sender}\n{number}\n{quoted(recipients)}\n{quoted('')}\n{quoted('')}\n{quoted(date)}\n{quoted(subject)}\n{status}\n"

        text += "*** END OF DUMP ***\n"

        for number in sorted(self.texts):
            text += f"{number}\n{quoted(self.texts[number])}\n"

        text += f"+++ END OF DUMP +++\n*** Begin MALIAS ***\n{len(self.lists)}\n"

        for owner, name, description, members in self.lists:
            text += f"{owner} {len(members)}\nN:{one_line(name)}\nD:{one_line(description)}\n" + "".join(f"{n}\n" for n in members)

        return text


# ---------------------------------------------------------------- Writing

def one_line(text):
    return re.sub(r"[\r\n]+", " ", text)


def quoted(text):
    """A text between quotes, as in docs/Code/FLATFILE_FORMAT.md"""
    names = {"\n": "\\n", "\r": "\\r", "\t": "\\t", "\x1b": "\\e", '"': '\\"', "\\": "\\\\"}
    return '"' + re.sub("[\\x00-\\x1f\\x7f\"\\\\]", lambda m: names.get(m.group(0)) or f"\\x{ord(m.group(0)):02x}", text) + '"'


def now():
    return datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")


def charset(text):
    return "legacy" if text.isascii() else "utf-8"


def finished(text):
    """The bytes of a file, with its last line"""
    data = text.encode("utf-8", "replace")
    return data + f"+END {len(data)} {zlib.crc32(data):08x}\n".encode()


def game_text(game):
    body = "+ATTRIBUTES\n"

    for number, name, flags in sorted(game.definitions.values()):
        body += f"attribute {number} {quoted(name)}{' ' + ','.join(sorted(set(flags))) if flags else ''}\n"

    body += "+OBJECTS\n"

    for number, obj in sorted(game.objects.items()):
        body += f"\nobject {number}\ntype {obj.kind}\nname {quoted(one_line(obj.name))}\n"
        body += "".join(f"{field} {getattr(obj, field)}\n" for field in ("location", "zone", "contents", "exits", "link", "next", "owner", "parent", "money"))
        body += f"flags {' '.join(obj.flags)}".rstrip() + "\n" + f"powers {' '.join(obj.powers)}".rstrip() + "\n"
        body += "".join(f"{field} {value}\n" for field, value in (("modified", obj.modified), ("created", obj.created)) if value)

        for name, owner, flags, text in obj.attributes.values():
            # The flags always come after an owner
            details = (f" owner={obj.owner if owner is None else owner}" if owner is not None or flags else "") + (f" flags={','.join(flags)}" if flags else "")
            body += f"&{name}{details} {quoted(text)}\n"

        body += "end\n"

    highest = max([n for n, _, _ in game.definitions.values()] + [FIRST_USER_ATTR - 1])
    return (f"+TINYMUSH-DATABASE 1\nserver import_flatfile.py\ndate {now()}\ncharset {charset(body)}\nobjects {max(game.objects) + 1}\n"
            f"next-attribute {highest + 1}\nrecord-players {game.record_players}\n{body}")


def module_text(name, content, objects, game_file):
    return (f"+TINYMUSH-MODULE 1\nmodule {name}\nmodule-version import_flatfile.py\nserver import_flatfile.py\ndate {now()}\ncharset {charset(content)}\n"
            f"objects {objects}\ngame-flatfile {len(game_file)} {zlib.crc32(game_file):08x}\n+DATA\n{content}")


def detect(reader, tinymux1):
    """What wrote this file"""
    start = reader.peek(400)

    if start.startswith(b"+TINYMUSH-DATABASE"):
        raise ImportFailure("this is already a flatfile of TinyMUSH 4: load it with ./netmush --load-flatfile")

    if re.match(rb"\+T\d", start):
        raise ImportFailure("this is a flatfile of TinyMUSH 3: load it with ./netmush --load-flatfile")

    found = re.match(rb"\+X(\d+)", start)

    if tinymux1 and not found:
        raise ImportFailure("--tinymux1 is only for the flatfiles of TinyMUX")

    # TinyMUX 1 can leave out some fields of the objects: zone, link, parent, the words of flags, the powers, or the quotes
    if found:
        return OldReader if tinymux1 or int(found.group(1)) & 0xF2300 != 0xF2300 else MuxReader

    if re.match(rb"\+V-?\d+\s+(dbversion|savedtime|\+FLAGS)\b", start) or re.match(rb"\+V-?\d+\s+~", start):
        return PennReader

    if re.match(rb"\+V\d+\s+(\+[SNAF]\d|-R\d|!\d)", start):
        # The fields of an object of RhostMUSH end with a list of zones, and the list with -1
        fields = re.search(rb"(?s)\n!\d+\n[^\n]*\n(.*?)\n(?:<|>\d+)\n", reader.data)

        if fields and fields.group(1).endswith(b"\n-1"):
            return RhostReader

        return OldReader

    raise ImportFailure("this is not a flatfile of TinyMUX, PennMUSH, RhostMUSH or TinyMUSH 2. With TinyMUX, write one with db_unload. The database of PennMUSH is one: data/outdb.gz")


ABOUT = """\
Convert the game of another server into a flatfile of TinyMUSH 4: TinyMUX,
PennMUSH, RhostMUSH or TinyMUSH 2. A flatfile of TinyMUSH 3 needs no conversion.
The old files are only read."""

GUIDE = """\
the files of the old game:
  server       old                             --channels      --mail
  TinyMUX      written by db_unload            comsys.db       mail.db
  PennMUSH     data/outdb.gz                   data/chatdb.gz  data/maildb.gz
  RhostMUSH    data/netrhost.db.flat,          -               -
               written by @dump/flat
  TinyMUSH 2   written by db_unload            -               -

the files that it writes, in the directory of the new flatfile:
  <new>                      the database
  netmush_mod_comsys.FLAT    the channels, with --channels
  netmush_mod_mail.FLAT      the mail, with --mail
  Keep these names: the server looks for them when it loads the database.
  Nothing is written if one of them exists, or if an old file is damaged.

examples, in the directory of the game:
  mkdir import
  python3 scripts/import_flatfile.py game.flat import/new.flat \\
      --channels comsys.db --mail mail.db
  ./netmush --load-flatfile import/new.flat

before you open the game:
  - Read the list "To check" that the program prints, and keep it: it says
    what has no equivalent here, with the objects.
  - Look for "PLAYERS WITHOUT A PASSWORD": anybody can connect to them.
  - The server deletes the mail older than 14 days when it starts. To keep it,
    put "mail_expiration -1" in configs/netmush.conf before you load the game.
  - Then delete the converted files: they have the passwords.

The exit status is 0 if the game was converted, 1 if it cannot be, and 2 if the
command is wrong. The whole procedure is in docs/CONVERTING.md. The program
export_flatfile.py does the opposite."""


def main():
    parser = argparse.ArgumentParser(description=ABOUT, epilog=GUIDE, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("old", help="database of the old game. The program finds which server wrote it, and can read it compressed with gzip")
    parser.add_argument("new", help="flatfile to write. It must not exist")
    parser.add_argument("--channels", metavar="FILE", help="also convert the channels, in this file of TinyMUX or PennMUSH")
    parser.add_argument("--mail", metavar="FILE", help="also convert the mail, in this file of TinyMUX or PennMUSH")
    parser.add_argument("--tinymux1", action="store_true", help="the game is from TinyMUX 1.x, whose files can look like those of TinyMUX 2: "
                        "also give their new name to ifelse(), iter(), list() and pmatch()")
    options = parser.parse_args()
    report = Report()
    game = Game(report)

    try:
        reader = Reader(options.old)
        kind = detect(reader, options.tinymux1)

        if kind is RhostReader and (options.channels or options.mail):
            raise ImportFailure("the mail of RhostMUSH is not known, and its channels are softcode, in the database")

        kind(reader, game).read()
        game.finish()
        files = {options.new: finished(game_text(game))}
        directory = os.path.dirname(options.new)

        for name, path, what in (("comsys", options.channels, Channels), ("mail", options.mail, Mail)):
            if path:
                part = what(Reader(path), game)
                part.read(kind in (MuxReader, OldReader))
                place = os.path.join(directory, f"netmush_mod_{name}.FLAT")
                files[place] = finished(module_text(name, part.output(), max(game.objects) + 1, files[options.new]))

        # The attributes can have passwords: nobody else reads these files
        for place in files:
            if os.path.exists(place):
                raise ImportFailure(f"{place} already exists")

        for place, data in files.items():
            with os.fdopen(os.open(place, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600), "wb") as f:
                f.write(data)

        if kind is MuxReader and mux_colors.version == 1:
            report.add("If this game is from TinyMUX 1.x, start again with the option --tinymux1: some functions of its softcode must be renamed")
    except (ImportFailure, OSError, EOFError, zlib.error) as problem:
        sys.exit(f"Cannot import: {problem}")
    except (ValueError, KeyError, IndexError) as problem:
        sys.exit(f"Cannot import: {options.old} or another file is damaged ({type(problem).__name__}: {problem})")

    counts = {kind: sum(1 for o in game.objects.values() if o.kind == kind) for kind in ("room", "thing", "exit", "player")}
    print("Converted: " + ", ".join(f"{n} {kind}{'s' * (n != 1)}" for kind, n in counts.items()) + f", {len(game.definitions)} attributes of the players.")
    print("Written: " + ", ".join(files))

    if report.lines:
        print("\nTo check:\n" + report.text())


if __name__ == "__main__":
    main()
