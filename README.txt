Aisle Rush | Shield bubble | UE 5.7
==================================
1. With the editor closed, extract next to Aisle_Rush.uproject. No existing HUD or character files need replacing. Build Aisle_RushEditor (Win64 Development) in Visual Studio.
2. In Unreal, enable Python Editor Script Plugin and Editor Scripting Utilities under Edit > Plugins, then restart if required.
3. Before Play, run File > Execute Python Script and choose Tools/BuildAisleBubble.py. Wait for shader compilation. Confirm M_AR_Bubble exists at Content/MyStuff/FX/AisleBubble. Existing assets at that path are skipped. The script runs only in the editor.
4. Play with two local players. Face the other character and use a shield. The first-person owner retains their HUD. The rival sees a blue sphere. Throw a product at the shielded player to check contact rings. Reuse shield before expiry, then wait for the last-second pulse and 0.26 s dissolve. Test each side.
5. For a packaged build, include /Game/MyStuff/FX/AisleBubble under Project Settings > Packaging > Additional Asset Directories to Cook. Commit the generated material with the two new source files so teammates can use the effect without running Python.

Console defaults (change in AisleBubbleFX.cpp to persist)
Aisle.ShieldRadius 86
Aisle.ShieldLift -3
Aisle.ShieldGlow 1
Aisle.ShieldLight 1

Radius and lift scale with capsule half-height. Lift is measured from the feet to the bubble bottom. Use a negative lift if the orb floats. Set ShieldLight to 0 for no floor lighting. No gameplay collision is added. A ripple requires a product collision event on the protected actor. Local split screen follows HasShield() and GetRemainingShieldTime(). Network replication is unchanged.

Missing sphere? Check Output Log for AisleBubble and material compiler errors. Stop PIE before generating the material. The editor script is a one-time tool and should not run during a match.
