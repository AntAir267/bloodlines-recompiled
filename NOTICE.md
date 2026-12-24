# Credits

This project grew out of [Bloodlines-MacOS-Metal](https://github.com/Alyx-ML/Bloodlines-MacOS-Metal) by
Alyx-ML, the first native version of the game, under the GNU General Public License, version 3, as this
repository is. Part of port/up_fixes.c, tools/disasm.py and tools/xref.py are its code, changed for this port
in December 2026. Its notes and code also showed how several parts of the game work and what to do about them:
the start without vampire.exe, the controller layout, the dialogue answers, the video memory report, the wide
view, and what the patch's plugins change. The files in port/ that follow it say so at the top.

The translator and most of the runtime are the [AntiStatic Recomp
Toolkit](https://github.com/AntAir267/AntiStatic-Recomp-Toolkit) (Unlicense), with its own NOTICE.

Also used as a reference: [vampire-decomp](https://github.com/otonomy/vampire-decomp) by otonomy and
contributors (CC0 1.0).

The Unofficial Patch 12.0 fixes built in here follow the patch by Wesp5 (Werner Spahl) and contributors, and
its mod loader by Behar, Psycho-A and TheWarsEnd, with fixes credited there to L@Zar0, atrblizzard and others.
What they change and where was read from the loader and its plugins; apart from Alyx-ML's part above, the code
here is our own, and none of their files are in this repository.
[vtmb-tweaks](https://github.com/c6-dev/vtmb-tweaks) is by c6 (GPL); its fixes are redone in port/up_tweaks.c.

Ambient occlusion (port/ao.c, shaders/post) follows Scalable Ambient Obscurance by Morgan McGuire, Michael
Mara and David Luebke (HPG 2012); the code comes from our own L.A. Rush port.

The download also carries SDL3 (zlib licence), FFmpeg (LGPL 2.1 or later, with its source), Zig (MIT), Python
(PSF licence), Capstone (BSD) and innoextract (zlib licence). Their licences are in it.

Vampire: The Masquerade - Bloodlines belongs to its owners. This is an unofficial fan project, not affiliated
with or endorsed by them.
