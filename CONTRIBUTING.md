# Contributing

The project: https://github.com/VFacure/HOI4_Map_Rotator

What I need most is ports. The DLL carries a table of known Hearts of Iron IV builds matched by PE timestamp and image size, with a byte-pattern scanner as fallback. When a game patch moves or changes the camera or panning code, the mod turns itself off until that build is ported.

Ports are made with an AI coding agent. If you have an agent, please port your own game version and open a pull request, and only open an issue if you can't. I can only build and verify the versions I have on Steam, so a build from another store has to come from someone who owns it.

Bug reports are welcome too. For new features, open an issue before writing code.

## Port it with your agent

Fork and clone the repo, open it in your agent (Claude Code, Codex, or any agent that can run commands on your PC) and give it this:

> Read `docs/PORTING.md` (https://github.com/VFacure/HOI4_Map_Rotator/blob/main/docs/PORTING.md) and follow it to port this repository to my Hearts of Iron IV executable at `<path to hoi4.exe>`. Do not start the game: ask me when the in-game test is due. Stop and ask me before you change any hook logic.

You'll need Windows 10 or 11 (64-bit), Git, Python 3.10 or later, PowerShell, and an x64 LLVM-MinGW toolchain (`clang++`). The agent runs the port tool, builds the DLL and runs the offline tests. At the end it asks you to test the built `version.dll` in-game and hand back `hoi4_map_rotator.log`.

## Can't port it?

Open an [Unsupported Hearts of Iron IV version](https://github.com/VFacure/HOI4_Map_Rotator/issues/new?template=unsupported_version.yml) issue and attach `hoi4_map_rotator.log` from your Hearts of Iron IV folder. It has your executable's PE fingerprint and which hook site missed.

## Your pull request

Fill in the template. It asks which AI agent made the port, your game version, store, `hoi4.exe` SHA-256, and `hoi4_map_rotator.log` from your game test. [docs/PORTING.md](docs/PORTING.md#what-the-pull-request-contains) lists the files that go in.

Never include any `.exe`, `.dll` or `.bin` file, bytes taken from the game, or a save. Hearts of Iron IV belongs to Paradox Interactive. The repo only records hashes, relative addresses and pattern definitions.

## How I accept a port

If I can get the build, as with any Steam version of the Windows game, I download your exact executable, check its SHA-256, rerun the port tool and test suite, and play-test it myself. If it holds, I merge it and list your version as *verified by me*.

If I can't get the build (Microsoft Store, Game Pass or another store), I take it in good faith. Your pull request needs the executable's SHA-256, its store, and `hoi4_map_rotator.log` from a real launch showing every hook active. I review the diff myself and list the build as *verified by contributor*, or *verified by me* if I ever get that build.

If something doesn't hold, I'll say what in the pull request. You get credit in the changelog.

## License

The code is MIT-licensed ([LICENSE](LICENSE)), and by contributing you agree that your contribution is too.
