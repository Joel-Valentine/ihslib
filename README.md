```
 _____  _   _  _____  _  _  _     
|_   _|| | | |/  ___|| |(_)| |     Steam    
  | |  | |_| |\ `--. | | _ | |__     In-Home
  | |  |  _  | `--. \| || || '_ \      Streaming
 _| |_ | | | |/\__/ /| || || |_) |       Library
 \___/ \_| |_/\____/ |_||_||_.__/ 
```

IHSlib is a library to do discovery, authorization and streaming
for [Steam Remote Play](https://store.steampowered.com/remoteplay) protocol.

Based on [reverse engineering work](https://github.com/mariotaku/steamlink.py) of Steam Link hardware, its goal is to
be core of fully featured Steam Remote Play client.

This project is licensed under LGPL v3.

## webOS controller fork

The [`webos-controller`](https://github.com/Joel-Valentine/ihslib/tree/webos-controller) branch is the pinned `core` submodule of [IHSplay – Joel](https://github.com/Joel-Valentine/ihsplay/tree/webos-controller). It builds on [tijavo/ihslib's webOS fixes](https://github.com/tijavo/ihslib/tree/webos-fixes), including current Steam pairing and recovery from incomplete frames, and adds:

- Receive-window handling that discards retransmits of already-consumed packets instead of letting stale slots block later packets.
- Native SDL DualSense touchpad clicks and up to two contacts. The client negotiates the report size and version with Steam, timestamps extended reports, and sends click transitions with the current finger state. There is no mouse or keyboard mapping.
- Correct HID capability replies: the report advertises touch support, and the reply's result is the number of bytes returned. A zero result can make the host ignore an otherwise valid capability payload. Incoming setup writes are validated by opcode size so the two-byte format command is accepted.

The application workflow runs `tests/session/test_packets_window.c` and `tests/session/test_native_touchpad_report.c` before packaging webOS. For hardware validation, check finger position and click separately in Steam's controller tester, then test in-game. The [application README](https://github.com/Joel-Valentine/ihsplay/blob/webos-controller/README.md) covers installation and the pinned-submodule update process.

The fork-specific controller work and documentation were assisted by **Grok Build using GPT-6.2 Sol**.

## Credits

[SteamDatabase/Protobufs](https://github.com/SteamDatabase/Protobufs) - Up-to-date protobufs thanks to this project!

[Steam-Link-PS5](https://github.com/jmelovich/steam-link-ps5) - Reference for the native touchpad report layout and feature-reply behavior.