Fallout 4 consumption gate 0.5.0 | Development source | Runtime 1.11.240
No DLL or PEX included. The Windows build and gameplay are unverified.

1. Build the DLL using ONE of these methods.
   Local Windows build with Git, Xmake 3+ and Visual Studio C++ x64
   From Native run powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\BuildNative.ps1
   This downloads the supplied CommonLibF4 revision, its matching submodules
   and MinHook via Git and Xmake. It writes inside the build folder and tool
   caches. The source ZIP alone has an empty lib/commonlib-shared folder.

   GitHub Actions alternative
   Use ONLY the contents of Native as the repository root, including the
   .github folder. Do not upload the parent mod, game scripts or address data.
   Download the SOConsumptionGate-0.5.0 artifact and extract its DLL to Native.
   Both methods require network access for dependencies.

2. From the parent folder run Build.ps1 as described in ../README.txt.
   Install the generated package in a disposable test profile with matching
   F4SE, Address Library version-1-11-240-0.bin and the parent requirements.
   The DLL goes in Data/F4SE/Plugins. Check SOConsumptionGate.log in the
   Fallout4/F4SE logs folder for "Consumption gate active". Without both
   hooks the script alone cannot guarantee that an item stays in inventory.

3. Check gameplay before using any real saves
   Set food to 30 and drink to 50. At 70 and 31 fullness try food from
   inventory, favourites, quick keys and animation mods. Verify no inventory
   loss, healing, rads, sound, animation or changed effects. At 30 and 29
   check one use, reset to 100 and replacement of the old timer. Repeat
   with drinks at 51, 50 and 49. Use one of each back to back and spam
   clicks. Check medicines, NPCs, non-Survival, direct water, quest items,
   load and difficulty changes. Test 0 and 100. The game's standard denial
   message may appear. Record any path that consumes without a refill.

Design and remaining risks
   CanEquip preserves the game's refusals and uses kNoEquipKeyword above
   threshold. It does not change keywords or reserve a use. EquipObject
   rechecks and reserves only the relevant channel. The reservation expires
   on a refill receipt, a failed engine call, a reset or after five seconds.
   Verify queued calls and animation mods. A missed or delayed equip event,
   unknown keywords, a scripted effect bypassing both functions or competing
   hooks can defeat protection. Test both chem hooks in game.
   852/853 are threshold globals. 854/855 hold exact remaining percentages
   (-1 when disabled). 856/857 acknowledge fills. HUD debt never gates use.

Verification
   python verify.py commonlibf4-main.zip "Address Library for F4SE Plugins.zip"
   g++ -std=c++20 test.cpp -o test
   ./test
   The address table and CommonLibF4 declarations matched for the attached
   revision. Address presence does not prove the live engine path.
   The portable tests and a separate simulated adapter test passed. The
   simulator used copied method declarations with substitute game objects.
   No Windows binary or in-game behaviour was validated.

0.5.0 classification
The manager registers direct water items in 85A, thirst-quenching
keywords in 859 and antibiotics in the 822 medical list. Medicine and
Stimpak tags override food and beverage keywords. Normal item costs
still apply. Test loaded saves and new games, including a full meter
and an item carrying both medical and food keywords. The simulated
adapter used substitute form lists. Check actual script-added entries
and RobCo edits in game before relying on the gate.

0.5.0 chem gate
Native dose checks run on recognised player chem attempts. No frame loop.
An in-flight chem is reserved for up to 1.5 real seconds or until recognised.
A second quick use may briefly be rejected. Active effects are read in the
hook. No effect references survive the call. Verify the threading, animation
and queued equip behaviour in a disposable profile. Existing effects are
not dispelled. The MCM diagnostic reads Garden of Eden separately and may
disagree on inactive effects and complex stacks.
Run g++ -std=c++20 dose_test.cpp -o dose-test and ./dose-test for the policy.
