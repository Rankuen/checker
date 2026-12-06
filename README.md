rankuen checker
----

small windows tool that shows what a pc is running: system info, security state (secure boot,
tpm, vbs, hvci, test signing...), installed anti-cheats and debugging tools, and every hardware
serial. the report can be exported to a text file for support.

no driver, nothing is sent anywhere. everything comes from the registry, smbios, wmi, setupapi
and a few storage ioctls.

c++23 host on webview2, ui in react + tailwind, bundled into one html file that is embedded in
the exe.

build
----

visual studio 2022 (desktop c++), node 20+, webview2 runtime (already on windows 11).

open checker.sln, release | x64, build. nuget pulls the webview2 sdk and the ui is built before
the resources. output is bin/Release/checker.exe. release asks for admin, debug doesn't.

working on the ui alone, with sample data:

    npm --prefix web run dev

notes
----

- if a standard user elevates with another account's credentials, per-user data (programs
  installed for that user, store packages, the export folder) belongs to that account.
- tpm ek hash is sha-256 of the der subjectpublickeyinfo.
- the install date is reset by every feature update.

references
----

- https://www.dmtf.org/standards/smbios (dsp0134)
- https://learn.microsoft.com/windows/win32/fileio/working-with-nvme-devices
- https://learn.microsoft.com/microsoft-edge/webview2/
