rankuen checker
----

small windows tool that shows what a pc is running: system info, security state (secure boot,
tpm, vbs, hvci, test signing...), installed anti-cheats and debugging tools, and every hardware
serial. the report can be exported to a text file for support.

no driver, nothing is sent anywhere. everything comes from the registry, smbios, wmi, setupapi
and a few storage ioctls.

![checker](docs/screenshot.png)

usage
----

grab checker.exe from [releases](https://github.com/Rankuen/checker/releases), run it and accept
the uac prompt. the scan runs on its own when the window opens. the download icon at the top
saves everything to a .txt, the eye on the serials page blurs the values before a screenshot.

needs the webview2 runtime, which windows 11 already has.

build
----

visual studio 2022 (desktop c++), node 20+.

open checker.sln, release | x64, build. nuget pulls the webview2 sdk and the ui is built before
the resources. output is bin/Release/checker.exe. release asks for admin, debug doesn't.

c++23 host on webview2, ui in react + tailwind bundled into one html file embedded in the exe.
to work on the ui alone, with sample data:

    npm --prefix web run dev

notes
----

- tpm ek hash is sha-256 of the der subjectpublickeyinfo.
- the install date is reset by every feature update.
