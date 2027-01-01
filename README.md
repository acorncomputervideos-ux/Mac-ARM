<p align="center"><img src="art/brand/Ninefold_OS_Logo_transparent_1024px.png" alt="Ninefold OS" width="420"></p>

# Ninefold — a Mac OS 9-style operating system for the Raspberry Pi 400

An open-source, **ARM-native, bare-metal** operating environment modelled on
Mac OS 9: Platinum desktop, Toolbox-compatible APIs and, eventually, classic
PowerPC and 68k applications through CPU translation. It boots straight from
the SD card. There is no Linux underneath, and it is not SheepShaver.

> **Status: refinement R2** (after milestone 9b). It boots on the Pi 400's Cortex-A72, turns on the
> MMU and caches, manages all RAM, takes interrupts (GIC-400), runs kernel
> threads on all four cores with preemptive scheduling, reads the SD card
> (including Apple Partition Map disks), and reads and writes FAT32 with
> long file names. It draws a Platinum-style desktop at 1024×768 with
> pull-down menus, a file browser with text and picture viewers, a Desktop
> Settings panel that saves to the card, a CPU Monitor and a parallel
> fractal demo. New builds can be sent over serial, with no SD card swapping.
> Milestone 5 adds a USB stack (xHCI, hubs, HID keyboard and mouse) that
> passes automated tests in QEMU, and since 0.49.1 works on a real Pi 400:
> PCIe, the VL805 controller and the built-in keyboard and a mouse
> ([docs/USB.md](docs/USB.md)).
> R4 adds USB sticks and card readers, ten keyboard layouts and a clock
> kept across restarts (the Pi 400 has no battery clock).
> The serial console still works as an input. Milestone 6a starts the
> Toolbox: a Mac-format Memory Manager (handles in a big-endian guest
> address space), a Resource Manager, and a Font Manager drawing the
> desktop with bitmap fonts loaded from the SD card. Milestone 6b adds
> QuickDraw: ports, regions, clipping, patterns, shapes, text and
> `CopyBits`, drawing into the screen. Milestone 6c adds the Event,
> Window and Menu Managers, and the desktop is now a Toolbox application:
> its menus and windows come from resources, several windows can be open,
> dragged, zoomed and collapsed, and menus are sticky as in Mac OS 8.
> Milestone 6d adds the Control Manager (buttons, check boxes, radio
> buttons, scroll bars, progress bars), monostyled TextEdit and the Dialog
> Manager with alerts: the Files and Text windows scroll with scroll bars,
> New Folder asks for a name in a dialog, and Restart and Shut Down ask
> first. Since 6e every window draws its contents with QuickDraw
> through its own port, and the system font is built in
> ([docs/TOOLBOX.md](docs/TOOLBOX.md)). Milestone 7a reads the Mac's own
> disks: HFS and HFS Plus volumes, read-only, with resource forks, from SD
> card partitions and from disk image files (raw, DiskCopy 4.2,
> partitioned) ([docs/FILESYSTEM.md](docs/FILESYSTEM.md)). Milestone 7b
> gives files on the FAT32 card their Mac parts too: resource forks and
> Finder info from the `._` (AppleDouble) files macOS writes, and from
> MacBinary files. Milestone 7c makes the Files window a Finder window
> with icons: an application's own icon from its bundle, its documents'
> icons, custom icons, and original generic icons. Milestone 7d adds a desktop
> database, built by scanning the volumes, so a document shows its
> application's icon from any folder. Milestone 7e lets icons be dragged:
> within a window they stay where they are put (and where a Mac put them),
> dropped on a folder the file moves there, and View ▸ Clean Up lines them
> up. Milestone 7f copies between volumes: drag something from a Mac disk
> image onto the card's icon and it arrives with its resource fork and
> Finder info. Milestone 7g adds the Bin (with Empty Bin), File ▸
> Duplicate, renaming by pressing Return, and a "Replace?" alert when a
> name is taken. Milestone 7h runs native applications: AArch64 programs
> written in C against Ninefold's Toolbox, several at once alongside the
> Finder, cooperatively as on Mac OS, each with its own menu bar and
> windows; one that crashes is closed without taking the system down. Two
> samples, Sketch and Notes, are on the sample card
> ([docs/NATIVE.md](docs/NATIVE.md)). Milestone 8a adds the first piece
> for 68k applications: an interpreter for the 68000 and 68020 integer
> instruction sets, written from Motorola's manuals and checked opcode by
> opcode against a reference ([docs/M68K.md](docs/M68K.md)). Milestone 8b
> runs small classic 68k applications on it: their Toolbox calls (A-line
> traps) go to Ninefold's own Toolbox, their code segments load through a
> Segment Loader, and the Finder opens them as processes beside native
> ones. A sample, Hello 68k, is built from C with clang and is on the
> sample card ([docs/MAC68K.md](docs/MAC68K.md)). Milestone 8c gives them
> files: a File Manager on Ninefold's volumes, resource files by name,
> Standard File's Open and Save dialogs, and documents opened from the
> Finder; Jotter, a small 68k text editor, opens and saves text on the
> card. Milestone 8d adds writing resources and QuickDraw pictures
> (PICT, drawn and recorded): Jotter keeps each document's window state in
> its resource fork and shows a picture in its About box. Milestone 8e
> runs applications built with Retro68, an open-source GCC toolchain for
> classic Macs (its samples, and Almanac, an original sample), and adds
> the List Manager, the QuickDraw calls that were missing and some
> Toolbox utilities. Milestone 8f calls an application's own 68k window,
> control and menu definitions (`'WDEF'`, `'CDEF'`, `'MDEF'`; Swatches,
> an original sample, draws its menu and slider that way) and gives
> `NewWindow` a black-and-white port, as on a Mac. Milestone 8g adds SANE,
> the floating point 68k Macs did in software (Ninefold's own clean-room
> code, checked against the x87, glibc and libquadmath; Interest, an
> original sample, works out loans with it). Milestone 8h gives the 68k
> interpreter a 68881/68882 floating-point coprocessor (Ninefold's own
> code on the same arithmetic, checked against the x87), so programs
> compiled for an FPU run; Plotter, an original sample built with
> `-m68881`, draws a Mandelbrot set with it. Milestone 8i fills in more of
> the Toolbox that ordinary programs call: the clipboard (Scrap Manager,
> shared with TextEdit), dates, times and sorting (International
> Utilities, with Ninefold's own US tables), the Script Manager's common
> calls, the Process Manager's process list, temporary memory, the Print
> Manager, pop-up menus, `PackBits` and
> `KeyTranslate`; Gazette, an original sample, shows them. Milestone 8j
> adds Apple events: the Apple Event Manager (Ninefold's own), the
> required events for programs that take them (Open Application, and Open
> Documents also when a document is opened in the Finder while its
> program runs), and events a program sends itself; Courier, an original
> sample, shows them. Milestone 8k lets programs send Apple events to
> each other and to the Finder and wait for the replies, and Restart and
> Shut Down ask programs to quit; Telegraph, an original sample, talks
> to Courier and the Finder. Milestone 9a starts on PowerPC programs
> with the processor: an interpreter for the PowerPC instructions
> programs run, checked instruction by instruction against a reference
> ([docs/PPC.md](docs/PPC.md)); milestone 9b adds its floating point,
> IEEE arithmetic done in software. Milestone 9c runs PowerPC
> applications on it: a PEF loader and Code Fragment Manager, and an
> InterfaceLib of Ninefold's own that reaches the same Toolbox 68k
> programs use, with Mixed Mode for callbacks; Almanac, Courier and
> Telegraph built for PowerPC with Retro68 run, Apple events and all.
> Milestone 9f adds shared libraries: a program's own PEF libraries,
> found beside it or in `ninefold/Extensions`, the Code Fragment
> Manager's calls (`GetSharedLibrary`, `FindSymbol` and the rest), and
> a clean-room MathLib on Ninefold's SANE arithmetic; Abacus and
> AbacusLib, an original sample, use all three. Refinement
> R1 polishes the desktop: an Application menu to switch between and
> hide programs, desktop icons for every volume, dragging that moves or
> copies into any folder or volume, Put Away from the Bin, and a Copy
> window with a Stop button. R2 gives native applications the File
> Manager (Notes opens and saves), a heap of their own freed when they
> quit, and room for 15 programs at once. Native applications also take
> the required Apple events: the Finder opens Notes's documents in it,
> and Shut Down asks it to quit, with a chance to save changes.
> Text is smooth (anti-aliased) everywhere, in seven font families
> made from freely licensed fonts under Ninefold names.
> Icons are Ninefold's own shaded drawings with soft edges, stored as
> 32-bit icons with an alpha mask
> ([screenshot](docs/media/ninefold-r2i-icons.png)).
> Each 68k program has its own heap, freed when it quits, and a bad
> handle or address from a program ends that program, not Ninefold.
> The Finder selects several items at once (Shift-click, a selection
> rectangle, Select All), moves the selection with the arrow keys or by
> typing a name, and sorts lists by name, date, size or kind
> ([screenshot](docs/media/ninefold-r1d-selection.png)).
> The hard disk, SD card and Bin have new icons, and the Bin shows
> when it has something in it
> ([picture](docs/media/ninefold-disk-bin-icons.png)).
> Milestone 11 adds sound and networking. Ninefold's own Sound Manager
> mixes channels, notes and sampled `'snd '` resources at 44.1 kHz for 68k
> and native programs, and `SysBeep` plays one of five original alert
> sounds ([docs/SOUND.md](docs/SOUND.md)). Ninefold's own TCP/IP stack
> (DHCP, DNS, ping, TCP, UDP) is tested against QEMU's network, and native
> programs can use it. Sonar, a sample, pings a host and plays a tone
> for each reply ([docs/NETWORK.md](docs/NETWORK.md)). The Pi 4 / Pi 400
> Ethernet driver works on a real Pi 400 (0.49.1); the HDMI audio driver
> is written but **not yet confirmed on real hardware**. Milestone 12 adds Appearance, Sound and Network control
> panels, six colour themes that apply in every program, and 36 more
> traps for 68k programs ([docs/APPEARANCE.md](docs/APPEARANCE.md),
> [screenshot](docs/media/ninefold-m12-panels.png)).
> Milestone 13 adds Wi-Fi for the Pi 400 (and Pi 4): Ninefold's own
> driver for the Broadcom/Cypress chip, scanning, WPA2 and open networks,
> and a Wi-Fi control panel ([docs/NETWORK.md](docs/NETWORK.md#wi-fi),
> [screenshot](docs/media/ninefold-m13-wifi.png)). It is tested only
> against a simulated chip and is **not yet tried on a real Pi 400**.
> Retro68 is not included: you build it yourself if
> you want it. No Apple ROM or
> system software is used. Most real 68k software
> still needs parts Ninefold doesn't have yet,
> and stops with a
> message naming the missing call. PowerPC applications that need a
> library Ninefold doesn't provide (QuickTime, for one)
> or a call its InterfaceLib lacks are refused with a message naming
> it. Since 0.50 PowerPC code is translated to ARM code as it runs
> (integer work, loads, stores and branches, and since 0.50.2 floating
> point, which calls the interpreter's exact soft-float routines from the
> translated code), which is much faster but not yet measured on a Pi.
> Since 0.53 68k code is translated the same way, with the interpreter
> taking the Toolbox traps, the FPU and the rarer instructions
> ([docs/M68K.md](docs/M68K.md#the-translator-053)).
> Since 0.54 PowerPC applications can use the network through Open
> Transport's calls (TCP and UDP endpoints, notifiers, names), answered
> by Ninefold's own stack; this is not Apple's Open Transport
> ([docs/PPC.md](docs/PPC.md#open-transport-054)).
> Since 0.55 68k applications can use MacTCP's `.IPP` driver for TCP
> (streams, synchronous and asynchronous calls, ASRs; no UDP and no name
> resolver), answered by the same stack; this is not Apple's MacTCP
> ([docs/MAC68K.md](docs/MAC68K.md#mactcp-055)).
> Since 0.56 68k applications run on a 68040: its double- and
> single-rounding FPU instructions, `MOVE16` and its cache instructions
> ([docs/M68K.md](docs/M68K.md#the-68040-056)).
> Since 0.57 desk accessories open from an application's Indigo menu:
> `'DRVR'` resources in the application or in `'dfil'` files in
> ninefold/Indigo Menu Items, run inside that application as under System
> 6. Scribble, an original note pad built with Retro68, is the sample
> ([docs/MAC68K.md](docs/MAC68K.md#desk-accessories-057)).
> Since 0.58 68k applications can use the same Open Transport calls as
> PowerPC ones, if they are built from source with Ninefold's own glue
> (`sdk68k/otglue68k.c`); ones linked with Apple's 68k Open Transport
> libraries still don't run. Wire, the sample, is built for both
> ([docs/MAC68K.md](docs/MAC68K.md#open-transport-058)).
> Since 0.59 they also have the Thread Manager (the same way), `FindFolder`
> and colour icons, and Ninefold has its own headers for programs
> written for Apple's Open Transport and Thread Manager interfaces. With
> them ssheven, a real SSH client for the classic Mac OS, builds
> unmodified and, in the host test harness, logs in to an SSH server and
> works as a terminal; quitting while connected still stops it, through
> a bug of its own ([docs/COMPAT.md](docs/COMPAT.md#ssheven-059)).
> Since 0.60 they have pop-up menu controls (ssheven's Preferences dialog
> works), the Time Manager and VBL tasks, the Notification Manager (its
> alert, Application menu mark and flashing icon on the desktop) and
> colour RGB pixel patterns; Metronome and Herald are the samples
> ([docs/MAC68K.md](docs/MAC68K.md#pop-up-menus-timers-notifications-and-colour-patterns-060)).
> Since 0.61 they have styled TextEdit (ArtfulType shows its Markdown's
> bold text and headings), `'ppat'` pixel patterns and the Drag Manager
> for drags between a program's own windows; Porter is the sample
> ([docs/MAC68K.md](docs/MAC68K.md#styled-textedit-pixel-patterns-and-the-drag-manager-061)).
> Since 0.62 drags go between programs and to and from the Finder: a
> program's drag dropped in the Files window leaves its files, text
> clippings or promised files there, and icons dragged from the Files
> window can be dropped into programs' windows
> ([docs/MAC68K.md](docs/MAC68K.md#drags-between-programs-and-with-the-finder-062)).
> New in 0.72, the desktop gained the classic conveniences, in original
> code and artwork: Indigo menu items (Note Pad, Stickies, Calculator,
> Scrapbook, Key Caps, Puzzle), Find and Make Alias, Labels, Cut/Copy/Paste
> of items, Recent Items, spring-loaded folders, a screen saver and Sleep,
> the Control Strip, the Launcher, the Chooser, interface sounds and help
> balloons ([docs/DESKTOP.md](docs/DESKTOP.md)).
> Since 0.71 a stress test opens all 14 bundled programs together and
> quits them, round after round, checking that memory comes back
> ([docs/COMPAT.md](docs/COMPAT.md#many-programs-at-once-the-stress-test)).
> Since 1.9 the first start is a proper welcome, with music and a tour by Edwin, and there is a
> login screen with your name, picture and password ([docs/WELCOME.md](docs/WELCOME.md)).
> In the Corner Shop since: **Paper Round**, which brings the news from the papers
> and websites you choose ([docs/PAPERROUND.md](docs/PAPERROUND.md)); **Earshot**, for podcasts
> ([docs/EARSHOT.md](docs/EARSHOT.md)); **Ninefold Radio**, a made-up station with its own records, adverts,
> and news about what has been happening on your computer ([docs/RADIO.md](docs/RADIO.md)); **Night Fair 2**,
> in the colours of a 16-bit arcade; **Dunfermline Manager 4**, drawn again from the stand to the boots; and **Death Keeps Time 4**
> (its people lit by the lamps of each room, a panel of lacquer and brass; twelve short cases, an album of cards, cuttings and records, who is who, and a
> cat to stroke; [docs/TESSEL.md](docs/TESSEL.md)).
>
> New in 1.7: **Bluetooth**, for headphones and speakers: a driver for the
> Pi 400's own chip, a stack and an encoder written for Ninefold, and a
> control panel. Tested against another make of Bluetooth on a PC, not yet on
> a real Pi ([docs/BLUETOOTH.md](docs/BLUETOOTH.md)). **Game controllers** by USB,
> Xbox, PlayStation and ordinary ones, for every game and the desktop too
> ([docs/CONTROLLERS.md](docs/CONTROLLERS.md)). And **Flipside**, a
> program for Soulseek that shares nothing unless you say so, and is plain
> about what the network can't keep secret ([docs/FLIPSIDE.md](docs/FLIPSIDE.md)).
>
> 1.7.3 adds 1280 x 720 (720p) to the screen sizes. 1.8 adds a clock with the
> weather and a few cities on the desktop, one Appearance window for themes and
> desktop pictures, smoother windows, a list of what Find found, and a chime.
>
> 1.7.2 lets you choose the refresh rate, in Desktop Settings. A 4K
> television is usually sent only 30 pictures a second; choose 60 Hz
> (1920 x 1080) for twice that. See
> [docs/DESKTOP.md](docs/DESKTOP.md#the-refresh-rate-172).
>
> 1.7.1 is for mice and keyboards without a wire: the pointer keeps up with a
> quick receiver, isn't held up by a busy screen, and a bad moment on the air
> no longer stops a mouse until it is plugged in again
> ([docs/USB.md](docs/USB.md#without-a-wire-171)).
>
> New in 1.6: **windows of any size, and games on the whole screen**. Drag a
> window's corner and a working program lays itself out again; a game's picture
> grows with it. Command-F, or the new Window menu, gives a game the whole
> screen ([docs/NATIVE.md](docs/NATIVE.md)).
>
> New in 1.8.6: **Edwin, worse**. Twice as much to say, knock-knock jokes, talking in his
> sleep, running about at three in the morning, and mugs pushed off the edges of windows
> ([docs/DESKTOP.md](docs/DESKTOP.md)).
>
> New in 1.8.4: **Flipside 2.0** with rooms, friends and wishes ([docs/FLIPSIDE.md](docs/FLIPSIDE.md)),
> **Party Line 2.0** with friends, remembered talk and links that open
> ([docs/PARTYLINE.md](docs/PARTYLINE.md)), and music that plays on behind the screen saver.
>
> New in 1.8.3: **Edwin talks**. A speech bubble over his head, now and then, with terrible
> advice in it, and five new meows. He can be hushed ([docs/DESKTOP.md](docs/DESKTOP.md)).
>
> New in Corner Shop: **VECTOR: Beyond the Grid**, a 3D platform adventure and the largest
> game there is for Ninefold. A small robot with one eye wakes two hundred and fifty years
> late and goes to put the lights back on: four worlds, twenty-one levels, four bosses, three
> endings ([docs/VECTOR.md](docs/VECTOR.md)).
>
> New in Corner Shop: **Square Go**, a fighting game for one or two in which eight people
> of Fife, one of them Edwin, settle things from the Glen to Anstruther harbour. Handbags,
> cabers and stovies ([docs/NATIVE.md](docs/NATIVE.md)).
>
> New in Corner Shop: **It Was Like That**. It is three in the morning, you are
> Edwin, and there are things on shelves. Push them off, and be found asleep in
> a box ([docs/INNOCENT.md](docs/INNOCENT.md)).
>
> New in 1.8.2 and in Corner Shop: **Edwin's Night Out 3D**, the rooftops of London again,
> all the way round: ten places to run, jump, climb and pounce through after that magpie.
>
> New in Corner Shop: **Engaged Tone 1.1**, the internet of 1997 by telephone, now with a
> proper dialler. A modem that screeches, pages that take their time, a phone bill, and
> all of it pretend.
>
> New in 1.8.1 and in Corner Shop: **Slime and Punishment**, snails taking turns to blow
> holes in a garden and in each other, for two to four teams; and **New Balls Please**,
> tennis for one or two on five courts, with a cat to beat. Both work with controllers.
>
> New in Corner Shop: **Quiz Night 2.0**, a general knowledge quiz round a board, for two
> to four at one computer, now in sixteen bit pixel art with nearly 1,400 questions ([docs/NATIVE.md](docs/NATIVE.md)).
>
> New in 1.5: **Christmas**. Snow falls behind the windows and settles on them,
> fairy lights hang under the menu bar, and Edwin has a hat for it. It comes by
> itself each December; Special > Snow and Lights is for the rest of the year.
> And **Knick-Knacks**: a lava lamp, a snow globe and a ball cradle; and
> **Edwin's Night Out**, a platform game over the rooftops of London; and
> **Skirting Board Grand Prix**, tiny cars all round the house, for one or two; and
> **Death Takes the Sleeper**, Mr. Tessel's second case: Hogmanay, 1927, a night
> train fast in the snow, and a dead man in Number Four ([docs/SLEEPER.md](docs/SLEEPER.md)).
>
> New in 1.4: the **Living Desktop**, flowing ribbons of colour painted
> by the computer that go from sunrise to night with the real day and, if you name
> your town, follow your weather, with rain on the glass. And **Edwin** the cat sleeps at night, bats
> at the pointer and brings you new mail ([docs/DESKTOP.md](docs/DESKTOP.md)).
> 1.3.3 gives folders their labels, in clear colours.
> 1.3.2 mends a grey line across Death Keeps Time when somebody spoke. With it
> comes Death Keeps Time 2.2 and **Midnight at Marrow Hall**, a board game
> inside the game ([docs/TESSEL.md](docs/TESSEL.md#midnight-at-marrow-hall-22)).
> 1.3.1 mends two marks left on the screen: a menu item on the desktop, and
> dotted lines across a window after a drag.
> New in 1.3: **Glass**, a smooth look for windows, menus and buttons: coloured
> gel, fine stripes, round corners and soft shadows, in blue and nine other
> colours; the picture themes are tailored to match
> ([docs/APPEARANCE.md](docs/APPEARANCE.md#glass-13)).
> New in 1.2: **Corner Shop**, a shelf of games, applications and new versions
> on the Internet, each with a Get or Update button
> ([docs/SHOP.md](docs/SHOP.md)); and eight **dressed themes**, with title
> bars, buttons and desktop pictures of their own
> ([docs/APPEARANCE.md](docs/APPEARANCE.md#dressed-themes-12)).
>
> New in 1.0: the **Installer**, which adds or updates one application from a
> package, without a new Ninefold ([docs/INSTALLER.md](docs/INSTALLER.md));
> **Tinker**, for making your own programs on Ninefold itself
> ([docs/TINKER.md](docs/TINKER.md)); a new **Web Browser** that lays pages out
> in columns, searches Google and has Preferences ([docs/BROWSER.md](docs/BROWSER.md));
> the **time** set over the internet, with time zones; mouse **wheels**, the
> **power** and volume keys, and the collapse box in every program
> ([docs/USB.md](docs/USB.md#wheels-power-and-volume-10)); Clean Up on the desktop;
> **About This Computer** and **CPU Monitor** redrawn; and **Dunfermline Manager
> 2**, with a new match view ([docs/DUNFERMLINE.md](docs/DUNFERMLINE.md)).
>
> New in 0.997: **Software Update**: a new version is installed from a file on
> a USB disk, or sent over the network, without writing the card again, and
> the version before is kept to go back to ([docs/UPDATE.md](docs/UPDATE.md)). A
> **Screen Saver** panel sets which one and after how long, and Edwin has one
> of his own, on the rooftops
> ([docs/DESKTOP.md](docs/DESKTOP.md#screen-saver-and-sleep)).
>
> New in 0.996: a tidier, more finished desktop. Drag across the **desktop** to
> select, and put the disks, the Bin and the browser where you like
> ([docs/DESKTOP.md](docs/DESKTOP.md#the-desktop-itself-0996)); a real **Get
> Info**; errors told in alerts, in plain words; long names on two lines; the
> control panels all in one style, with a pop-up menu for the screen size
> (1280 x 1024 on a new card, with the desktop pictures redrawn for it) and new
> Network and Wi-Fi panels; the
> number of items and the room left under each window's title; and a card with
> fewer things at the top. The pointer glides: the mouse is read far more often
> ([docs/USB.md](docs/USB.md)). [docs/HARDWARE-SETUP.md](docs/HARDWARE-SETUP.md#updating-without-writing-the-card-again)
> says how to update a card without writing it again.
>
> New in Corner Shop: **Corner Pocket**, pool from above, and **Green
> Baize**, snooker and pool in three dimensions, against six people or a
> friend ([docs/CUE.md](docs/CUE.md)).
>
> New, as a package for the Installer: **Ninefold Doom**, id Software's own
> engine (GPL) with the free Freedoom games, on the whole screen or in a
> window ([docs/DOOM.md](docs/DOOM.md)). The engine and the games are fetched
> by a script and are not in this repository.
>
> New, as a package for the Installer: **Party Line**, an IRC program: six
> networks at once, secure lines, accounts, a room list
> ([docs/PARTYLINE.md](docs/PARTYLINE.md)).
>
> New in 0.995: **Magpie**, a BitTorrent program: .torrent files and magnet
> links, fetched from many people at once and shared with them
> ([docs/MAGPIE.md](docs/MAGPIE.md)); and the disk now **fills the whole SD
> card** the first time Ninefold starts ([docs/STORAGE.md](docs/STORAGE.md#a-disk-that-fills-its-card-0995)).
>
> New in 0.994: **Force Quit** (Command-Option-Escape), and a program that
> stops answering no longer stops the others
> ([docs/DESKTOP.md](docs/DESKTOP.md#force-quit-0994)). File ▸ Quit works
> whatever has quit before; menus stay whole over a program that is drawing;
> the pointer keeps moving while the system is busy. Wi-Fi does its own WPA2
> handshake ([docs/NETWORK.md](docs/NETWORK.md)). Jukebox's buttons are
> smooth, and the people in Death Keeps Time speak in bleeps, each in their own.
>
> New in 0.993: **Death Keeps Time**, a point-and-click murder mystery set in
> the London of 1926: 29 places, about thirty people, six parts, and a small
> band ([docs/TESSEL.md](docs/TESSEL.md)).
>
> New in 0.992: **Dunfermline Manager**, a football manager's game of 1996-97:
> 202 clubs, the English and Scottish leagues and cups, and some 4,000 players
> of the time ([docs/DUNFERMLINE.md](docs/DUNFERMLINE.md)). And what you open
> flies out of its icon.
>
> New in 0.991: **Nimby**, a pixel-art city builder ([docs/NIMBY.md](docs/NIMBY.md));
> a **Control Strip** with twelve buttons and new pictures
> ([docs/DESKTOP.md](docs/DESKTOP.md#control-strip)); a new hard disk icon.
>
> New in 0.99: **Oompah** makes music: notes on a grid, a band of four and a
> drummer, and a recording for Jukebox, which now plays WAV files too
> ([docs/OOMPAH.md](docs/OOMPAH.md)).
>
> New in 0.98: **pictures in Foolscap**: drop in a photo, or paste a Paintbox
> drawing ([docs/FOOLSCAP.md](docs/FOOLSCAP.md)).
>
> New in 0.97: a **spelling checker**, British or American, in Foolscap and
> Letterbox ([docs/SPELLING.md](docs/SPELLING.md)).
>
> New in 0.96: **Galley** shows PDF files: what you print and other people's,
> with finding, copying and links ([docs/GALLEY.md](docs/GALLEY.md)).
>
> New in 0.95: **Foolscap**, a word processor with styles, lists, find and
> replace and PDF printing, which saves rich text that other computers open
> ([docs/FOOLSCAP.md](docs/FOOLSCAP.md)).
>
> New in 0.94: **Ledger**, a spreadsheet with formulas and charts
> ([docs/LEDGER.md](docs/LEDGER.md)); **Edwin**, a black cat, lives on the
> desktop now, and will purr if you stroke him
> ([docs/DESKTOP.md](docs/DESKTOP.md)); and Space in the Finder peeks inside
> a file without opening it.
> New in 0.93: a **driver for the Pi's 3D chip**, which Paper Wings uses when
> it passes its start-up trial ([docs/3D.md](docs/3D.md)); not yet run on a
> real Pi.
> New in 0.92: **Paper Wings**, a 3D game: fly a paper plane through the
> rings over an island, a canyon, snowy peaks and a harbour at night
> ([docs/NATIVE.md](docs/NATIVE.md#paper-wings-092)).
> New in 0.91: the **desktop pictures**, all redrawn
> ([art/wallpapers](art/wallpapers/README.md)).
> New in 0.90: four **themes with a look of their own** (Seven, Black &
> White, Jelly and Slab, [docs/APPEARANCE.md](docs/APPEARANCE.md#classic-looks-090)),
> and polish: a pointer that never flickers, tidier menus that go to an item
> when you type its letter, and a display check in the start-up log.
> New in 0.89: **Letterbox**, electronic mail: read, search, write, reply,
> send files, always over a secure line ([docs/LETTERBOX.md](docs/LETTERBOX.md));
> and every program's About box has its icon.
> New in 0.88: **Paintbox**, a painting program with brushes, a spray can,
> fills, patterns, stamps, words and effects ([docs/PAINTBOX.md](docs/PAINTBOX.md)).
> New in 0.87: **Chess**, against the computer at six strengths or against a
> friend, on a wooden board ([docs/CHESS.md](docs/CHESS.md)).
> New in 0.86: **sharing**, to get files on and off the Pi from any computer
> or phone in the house with its web browser
> ([docs/SHARING.md](docs/SHARING.md)); **Undo** in the Finder; and
> **drawers**, folders kept as tabs at the bottom of the screen
> ([docs/DESKTOP.md](docs/DESKTOP.md#drawers-086)).
> New in 0.85: the Raspberry Pi's start-up files no longer show in the
> card's window ([docs/DESKTOP.md](docs/DESKTOP.md#the-raspberry-pis-own-files)).
> New in 0.84: the **Web Browser** follows style sheets, and has tabs,
> cookies, a history that fills in addresses as you type, larger text,
> View Source and your own home page, picture buttons and a new start page
> ([docs/BROWSER.md](docs/BROWSER.md)); and the pointer turns into an
> **hourglass** while the computer is busy
> ([docs/DESKTOP.md](docs/DESKTOP.md#the-busy-pointer)).
> New in 0.83: **Shoebox**, for making boxes of cards of your own, with
> buttons, pictures, drawings, sounds and a small plain-English script
> language ([docs/SHOEBOX.md](docs/SHOEBOX.md)); and a much better **Web
> Browser**: tables, pictures, page colours, bookmarks, Find, copying, and
> saving pages and files ([docs/BROWSER.md](docs/BROWSER.md)).
> New in 0.82: **Tin Cans**, an instant messenger whose friends are played
> by Claude, by a model on your own PC, or by a simple script when there is no
> network ([docs/TINCANS.md](docs/TINCANS.md)); **secure connections**, a
> TLS 1.3 client written from the standards, which also gives the web
> browser `https://` ([docs/TLS.md](docs/TLS.md)); and three games: **Night
> Fair** (pinball), **Nine Greens** (miniature golf) and **Lost Cluster** (a
> mystery told in words) ([docs/NATIVE.md](docs/NATIVE.md)).
> The programs written to try one part of the system each are now in
> `Applications/Test Programs`, out of the way of the ones to use.
> New in 0.81: **Lightbox** shows PNG, JPEG, GIF and BMP pictures with a
> slideshow; **Daybook** is a calendar whose reminders come up whatever
> you are doing; **Gauges** shows how busy the computer is and what is
> running; **Unpacker** opens `.zip` archives with a double-click
> ([docs/NATIVE.md](docs/NATIVE.md)). Two new screen savers, a fish tank
> and a melting desktop, and a surprise or two
> ([docs/DESKTOP.md](docs/DESKTOP.md)).
> New in 0.80: **screenshots** (Command-Shift-3 for the screen,
> Command-Shift-4 for a part of it) and PNG pictures; **Patience**, the
> card game, with five hand-drawn backs; a **voice** of Ninefold's own and
> **Parrot**, which says what you type ([docs/SPEECH.md](docs/SPEECH.md));
> a desktop pet (since 0.94, Edwin the cat) and a pair of eyes in the menu bar
> ([docs/DESKTOP.md](docs/DESKTOP.md)).
> New in 0.79: up to 31 programs open together (15 before: a stress test
> with 17 found three small fixed limits in the Toolbox), three times the
> memory for programs (96 MB, up from 32), and an alert, as Mac OS gave,
> when a program can't be opened. `ninefold/log.txt` now starts with a
> hardware summary, the one file to send when something doesn't work on
> a Pi, and Wi-Fi tries three times, each more gently, to start
> ([docs/HARDWARE-SETUP.md](docs/HARDWARE-SETUP.md)).
> New in 0.78: **Jukebox**, a music player of Ninefold's own: MP3 files
> (its own fixed-point decoder, gapless), a library of songs, artists and
> albums from their tags, search, playlists, internet radio (stations by
> address or found in the radio-browser.info directory, with the songs'
> titles as they play) and five visuals that move with the music, in the
> window or full screen. The sample card has three short pieces of
> Ninefold's own music to try it with ([docs/MUSIC.md](docs/MUSIC.md)).
> New in 0.77: a new default desktop picture, "Ninefold", with the
> Ninefold OS logo ([docs/APPEARANCE.md](docs/APPEARANCE.md)).
> New in 0.76: BinHex files (`.hqx`, as old Mac archives offer their
> downloads) open as Mac files, programs too, with no unpacking, shown
> without their `.hqx` (0.76.1), and open faster (0.76.2) ([docs/FILESYSTEM.md](docs/FILESYSTEM.md)); Waddlers keeps your best
> score for each level.
> New in 0.75: Waddlers, a game of Ninefold's own in which little
> builders in hard hats walk from a hatch to a hut and you hand out jobs
> (Brolly, Stopper, Builder, Tunneller, Digger) to get enough of them home
> ([docs/NATIVE.md](docs/NATIVE.md#waddlers-075)); a goodbye screen when
> you shut down, with the start-up computer asleep under a night sky; the
> Finder's lists use programs' own small icons; and AppleSingle files
> (`.as`) open as Mac files ([docs/FILESYSTEM.md](docs/FILESYSTEM.md)).
> New in 0.74, the Appearance control panel has a choice of system font
> for the menus, window titles and dialogs, in applications too:
> Ninefold System, Grotesque, Book, Rounded, Casual, Future and a crisp
> Pixel font, all from fonts under the SIL Open Font License
> ([docs/TOOLBOX.md](docs/TOOLBOX.md#the-system-font-choice-074)).
> A smiling computer now greets you for a moment before the logo.
> New in 0.73, the six open-source programs of the second compatibility
> set were built and run: mill, csend, flynn, mac68Player and the
> cydintosh programs (68k) and the Aura web browser (PowerPC) all start.
> Aura draws its start page with its own fonts on the desktop. A
> program's window list now holds only its own windows, as on Mac OS
> ([docs/COMPAT.md](docs/COMPAT.md#step-2-for-the-second-set-073)).
> Mugshot, new in 0.71, builds police e-fit faces from a kit's pencil
> drawings (face shapes, haircuts, eyes, noses, moustaches, beards,
> glasses, scars) in front of a height chart ([docs/NATIVE.md](docs/NATIVE.md#mugshot-071)).
> Since 0.70 native Ninefold programs send Apple events (to each other,
> to 68k and PowerPC programs and to the Finder) and promise drag data
> they make only when it is dropped; Notes sends notes to Courier
> ([docs/NATIVE.md](docs/NATIVE.md#sending-apple-events-070)).
> Since 0.69.1 desktop icons stay where you put them, and the start-up
> log says how HDMI sound got on.
> Since 0.69 the desktop keeps what you drop on it, as a Mac's does:
> files from the Finder's windows and programs' drags stay there as
> icons, kept in a Desktop Folder on the card
> ([docs/FILESYSTEM.md](docs/FILESYSTEM.md#in-the-desktop)).
> Since 0.68 files a program drags onto the Bin go in the Bin, and Put
> Away brings them back.
> Since 0.67 the Finder frames the folder, volume or window a program's
> drag would go into while the drag is over it.
> Since 0.66 native Ninefold programs join drags: Notes takes text from
> any program and text files from the Finder, and its selected text
> drags out to other programs and to the Finder as a clipping
> ([docs/NATIVE.md](docs/NATIVE.md#drag-and-drop-066)).
> Since 0.65 MacTCP's name resolver is there, so programs that look
> names up with Apple's `dnr.c` glue work, and Clapkit's networking
> builds and connects ([docs/COMPAT.md](docs/COMPAT.md#065)).
> Since 0.64 68k programs have MacTCP's UDP calls, and Geomys, an
> open-source Gopher browser, builds and browses with them in the host
> test ([docs/COMPAT.md](docs/COMPAT.md#064)).
> Since 0.63 programs that ask for Times, Helvetica, Courier, Geneva,
> Monaco and the other classic fonts by name get the Ninefold family in
> that role (no Apple fonts are included), and the proportional families
> have 30 and 36 point sizes for headings
> ([docs/MAC68K.md](docs/MAC68K.md#fonts-by-their-classic-names-063)).
> Since 0.52 programs can print: the Print Manager makes a PDF of each
> document in a Printouts folder on the card, with shapes and text as
> vector graphics; and Colour QuickDraw's devices, offscreen graphics
> worlds and palettes are there for programs that ask about the screen
> ([docs/MAC68K.md](docs/MAC68K.md#colour-quickdraw-devices-and-printing-052)).
> See [docs/ROADMAP.md](docs/ROADMAP.md).

**The logo** is the Ninefold OS "9" face, with the Indigo Computers
mark. Both were supplied by the project's owner ([art/brand](art/brand/README.md)).
Since 0.74 a happy computer comes first: for about a second and a half
the display shows a smiling computer on a grey screen, which blinks
once, in the spirit of the classic Mac's start-up face but a drawing of
Ninefold's own (a monitor on a stand, with a keyboard and an antenna;
`hello()` in `src/ui/bootscreen.c`). Since 0.75 the same computer says
goodbye: Shut Down fades the logo to a night sky with stars and a moon,
where it sleeps under "It is now safe to switch off your computer.",
with Z's rising, for as long as the power stays on; Restart shows the
logo with "Restarting...". Then Ninefold shows its logo on its
start-up screen, which is up until the desktop is ready
([a recording in QEMU](docs/media/ninefold-boot.mp4),
[a still](docs/media/ninefold-boot-screen.png)): the logo fades in on a
soft gradient, a bar in the logo's indigo-to-amber colours fills, the
status line is in the System font, and a row of icons along the bottom
shows each part as it starts (processors, sound, USB, network, the SD
card). It uses the icon
in the menu bar and the About window. `tools/bootart.py` turns the PNGs
into the kernel's copies. The earlier folded-strip logo (`tools/logo.py`,
`docs/media/logo/`) is no longer used.

**The desktop pictures** are the Ninefold OS wallpaper collection, also
from the project's owner ([art/wallpapers](art/wallpapers/README.md)):
a picture for almost every Appearance theme, which changes with it
([docs/APPEARANCE.md](docs/APPEARANCE.md)). Ninefold reads them with a
JPEG decoder of its own, and they fill the screen.

![The Glass theme and the Appearance panel](docs/media/ninefold-themes-glass.png)

**Web Browser** (0.49) is on the desktop, above the Bin. It is a small
browser written for Ninefold, not a port of an existing one
([docs/BROWSER.md](docs/BROWSER.md)). It reads HTML over HTTP, and since
0.82 HTTPS (TLS 1.3 only), with Ninefold's own TCP/IP stack. It shows headings, lists, links,
tables, pictures, simple style sheets and forms in Ninefold's fonts, has tabs,
bookmarks, history and cookies, finds and copies text, saves files, and opens `.html` files from the Finder.
There is no JavaScript. Its start page points to sites
that are mostly words, such as FrogFind. It works on a real Pi 400
over Ethernet (0.49.1).

**About This Computer** (Indigo menu) was redrawn for 1.0. It
shows the version, built-in and unused memory and the processor, then a
row for Ninefold and each open program with its icon, its memory and a
bar for how much of it is in use
([screenshot](docs/media/ninefold-about-this-computer.png)). Since
0.50.1 it no longer opens by itself at start-up; `desktop.about = on` in
`ninefold/settings.txt` brings that back.

![Web Browser's start page](docs/media/ninefold-browser-home.png)

**This is not Apple's Mac OS 9.** Apple has not released classic Mac OS
source code. Ninefold is a clean-room reimplementation based on public
documentation (*Inside Macintosh*, Apple Technical Notes). It contains no
Apple code, ROMs or artwork. See [docs/FEASIBILITY.md](docs/FEASIBILITY.md).

## Quick start (macOS)

```sh
brew install llvm lld qemu
make            # -> build/kernel8.img
make run        # boot in QEMU with a test SD image (raspi4b on QEMU >= 9.0, else raspi3b)
make test       # host unit tests (needs: brew install dtc; mtools, dosfstools, hfsutils, unar optional)
                # the 68k interpreter's reference check also wants Unicorn: see docs/M68K.md
                # Hello 68k is built only if your clang can target m68k
                # (clang --print-targets | grep m68k); otherwise it is skipped: see docs/MAC68K.md
make test-usb   # USB stack (xHCI, hub, keyboard, mouse, hot-plug) on QEMU virt
make send PORT=/dev/cu.usbserial-XXXX   # load a build onto a real Pi over serial
```

Real hardware: [docs/HARDWARE-SETUP.md](docs/HARDWARE-SETUP.md). Since 0.68.1
Ninefold saves its start-up log to `ninefold/log.txt` on the card, for
machines with no serial cable.

![Milestone 7c in QEMU: a Finder window with icons from application bundles](docs/media/ninefold-m7c-icons.png)

## Layout

```
boot/config.txt            firmware configuration copied to the SD card
src/arch/aarch64/          start.S (boot + secondary cores), vectors.S (IRQ entry),
                           switch.S (thread switch), cache.S, link.ld
src/drivers/               board detection, PL011 UART, mailbox, framebuffer, timer,
                           interrupt controllers (GIC-400, BCM2836 local), SD host (SDHCI),
                           BCM2711 PCIe, xHCI USB host controller
src/kernel/                kernel_main, MMU, memory map/DTB, page allocator, heap,
                           spinlocks, mutexes, scheduler/threads, SMP bring-up, event queue,
                           block devices + cache, partition maps, storage thread,
                           FAT32 driver, HFS/HFS Plus reader, volumes and disk images (vfs),
                           AppleDouble/MacBinary (macfile), native application loader (elfload),
                           Mac Roman text, settings, serial kernel loader,
                           DMA pool, USB core + hubs, HID keyboard/mouse, USB thread,
                           self-tests, kprintf, exception/panic reporting
src/gfx/                   2D renderer (seed of QuickDraw), 7x13 bitmap font, BMP and JPEG decoders
src/toolbox/               Toolbox (clean-room Mac APIs): guest memory, Memory Manager,
                           Resource Manager, Font Manager, QuickDraw, Event Manager,
                           Window Manager, Menu Manager, Control Manager, TextEdit,
                           Dialog Manager and alerts, icons and bundles, desktop database,
                           File Manager, Standard File, Process Manager, built-in ROM resources
src/ui/                    desktop shell, file browser + viewers, Desktop Settings,
                           CPU Monitor, parallel demo, QuickDraw demo, original artwork;
                           uidraw: the shell's drawing kit on QuickDraw;
                           iconpos: where the user put icons (ninefold/positions.txt)
sdk/                       building native applications: headers, start-up, call stubs, app.mk
apps/                      sample native applications: Sketch, Notes (original)
src/m68k/                  68000/68020/68040 interpreter, with a 68881/68882 FPU (fpu.inc), and its translator (jit.c)
src/mac68k/                68k applications: A-trap dispatcher, Segment Loader, low memory
src/ppc/                   the PowerPC interpreter, translator (JIT) and PEF loader (original code, see docs/PPC.md)
src/sane/                  SANE: floating point for 68k applications (clean-room, see docs/SANE.md)
sdk68k/                    building 68k applications with clang: Mac.h, crt0, libc, app68k.mk
apps68k/                   sample 68k applications: Hello 68k, Jotter; retro68/: Almanac,
                           Swatches, Interest, Plotter (original, built with Retro68)
tools/traps68k.py          the A-trap table: dispatcher tables (traps_gen.inc), SDK Traps.h + glue
tools/mksaneconsts.py      SANE's constants (bits of pi/2, ln 2, 2/pi), computed exactly
tools/link68k.py           links 68k objects into 'CODE' resources and a ._ resource fork
tools/pefinfo.py           lists a PEF fragment's sections and imports, and what Ninefold lacks
tools/ppc_oracle.py        reference results for the PowerPC interpreter, with Unicorn (see docs/PPC.md)
tools/m68kfix.py           works around a clang m68k code generation bug (see docs/MAC68K.md)
tools/m68kspill.py         works around two more, in clang's m68k assembly
tools/mkapp.py             packages a native application (program + ._ resource fork)
tools/nfapi.py             the native application call list (src/toolbox/nfapi.h)
tools/mkfont.py            PCF/BDF -> C font converter (built-in fallback font)
tools/makebdf.py           outline/PCF fonts -> BDF bitmaps (run once, needs Pillow)
tools/mkrom.py             builds the built-in resources ('MENU', 'MBAR', 'WIND', icons) linked into the kernel
tools/icons.py             Ninefold's icons (original artwork) and icon family encoding
tools/bootart.py           the start-up screen's artwork and icon row, and the menu bar/About icon
tools/browserart.py        the browser's pictures (art/browser)
tools/busyart.py           the hourglass pointer (src/ui/busy_art.h)
tools/logo.py              the earlier folded-strip logo (no longer used)
tools/mksystem.py          builds System.rsrc ('FOND'/'NFNT' fonts) for the SD card
tools/rsrc.py              resource fork reader/writer
tools/mkupdate.py          files for Software Update
tools/mksdimg.py           test SD images (MBR/GPT/Apple Partition Map, FAT32 with files)
tools/mkhfsplus.py         HFS Plus / HFSX volume images from a folder (for tests)
tools/macfile.py           AppleDouble, MacBinary and DiskCopy 4.2 writers
tools/sendkernel.py        serial kernel loader client + console (no pyserial needed)
third_party/fonts/         X11 misc-fixed (public domain), bitmaps from Inter (OFL 1.1)
tests/                     host unit tests and test data; usb-virt/ runs the USB stack
                           on QEMU virt
docs/                      feasibility, architecture, roadmap, memory, kernel, storage,
                           file system, USB, Toolbox, native applications, hardware setup
```

## Licence

Original code: MIT (see `LICENSE`). Third-party material is listed in
`third_party/`. Raspberry Pi firmware is downloaded separately and is
covered by Broadcom's licence. It is not part of this repository.
