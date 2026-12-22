# Ace Throwing

Ace Throwing adds a low underhand toss, adjustable throw power and a trajectory preview to hand grenades in Arma Reforger. Load `ACE_Throwing` (`6B35AD90EA7C1F82`) on both the server and clients. Requires Arma Reforger and ACE Core. Use `dev.gproj` with ACE Core Dev for development.

## Controls

Equip a hand grenade. Tap the throw button to throw without a preview. Hold it for 0.2 seconds to see the guide, then release to throw.

| Control | Action |
| --- | --- |
| Right mouse button | Switch between overhand and underhand while standing or crouched |
| Mouse wheel while aiming | Adjust the current style's power by one level per tick |
| R while aiming, if cooking is enabled | Start the fuse on a timed grenade |

You start overhand at **5/5**. Underhand starts at **5/5**. Each style remembers its power for the session. Going prone forces overhand. Standing or crouching restores your preferred style. Alt freelook lets you look around without redirecting the throw.

Cooking is enabled by default. Hold the throw button and press **R** to start the fuse. The line and landing dot turn orange and nearby players hear the grenade's lever or fuse pop once, including the thrower. If you skip cooking, the pop plays on release instead. If a mission disables cooking, R keeps its normal cancel binding. The timer continues during the swing and the grenade can explode in your hand. Holding aim alone leaves the fuse untouched.

## Workbench attributes

Open `addon.gproj` in Workbench. Edit **Configs/ACE/Settings.conf** for shared defaults. To customize one mission, add **ACE_Throwing_SettingsComponent** to its Game Mode and expand **Ace Throwing → Settings**. The mission settings take precedence as a complete set. Save and start a new session to pick up edits. Use the same content on the server and clients.

| Group | Setting | Default | Options |
| --- | --- | --- | --- |
| Preview | Show trajectory and show landing dot | Both on | Enable either, both or neither |
| Preview | Short guide | Off | Overrides both preview toggles. The line fades from the active color’s opacity to zero over its last 20% and never shows a landing dot. |
| Preview | Short guide distance | 15 m | Choose 1–100 m along the arc. The guide ends sooner if it hits something. |
| Preview | Line thickness and dot radius | 2 px and 0.11 m | 1–8 px and 0.02–0.50 m |
| Preview | Preview color and live color | White at 50% opacity and opaque orange | Color pickers with opacity |
| Power | Power levels | 5 | 2–20 steps |
| Power | Overhand and underhand starting levels | 5 and 5 | 1 through the configured level count |
| Power | Overhand minimum and maximum speed | 15% and 100% | 10–100% of native launch speed, evenly spaced between endpoints |
| Power | Underhand minimum and maximum speed | 18% and 62% | 10–100% of native speed, independent of overhand |
| Power | Underhand power curve | 1.15 | 0.5–3. Use 1 for even speed steps or higher values for smaller steps near minimum power. |
| Throwing | Start underhand | Off | Choose the initial throwing style |
| Throwing | Underhand drop | 5° | Base angle below aim before loft (0–30°) |
| Throwing | Underhand loft | 22.5° | Scales from 12.5° to 22.5° with the default settings. Fades at steep angles. Set to 0° to disable loft. |
| Throwing | Allow cooking | On | Enable timed grenade cooking |

Starting levels are capped at the configured level count. Each style has its own speed limits. The maximum caps the minimum within that style. The preview and release use the same power and angle calculations.

At level aim, the default underhand throw adds 7.5° at level one, 12.5° at level three and 17.5° at level five after subtracting the 5° drop. The grenade leaves from waist height. A soft toss stays low, while a stronger toss rises higher. Actual contact depends on stance, aim, terrain and the grenade's physics.

**Upgrading from a test build** — The former `$profile:AceThrowing.json` file is ignored. Move any custom cooking and landing dot preferences into the attributes. The addon has no dedicated marker or cancel keys.

## How the throw works

The underhand animation keeps the stock pin pull and uses a right-arm swing so the free arm and legs can follow the walking animation. Releasing locks aim and power. Power changes launch speed, arm reach and follow-through. Light throws use the same release timing as hard throws. The grenade leaves the animated hand about 0.36 seconds into either stroke. A quick tap in either mode queues the same swing as a held throw. The first 1.20 seconds from pressing the button allow the pin pull and shoulder turn to finish. Cooking continues in real time.

The line starts at the estimated release point. The dot shows first contact with a surface, even if a cooked fuse will expire sooner. The guide uses world gravity, a swept sphere and drag calibrated for the stock M67. It cannot predict rolling, bounces or detonation. Movement, nearby obstacles and different grenade models can affect the result.

## Localization

`Language/ACE_Throwing_localization.st` contains the player-facing hints in Czech, English, French, German, Italian, Japanese, Korean, Polish, Brazilian Portuguese, Russian, Simplified Chinese, Spanish and Ukrainian. After editing the source table, regenerate the runtime tables in Workbench. Keep both power placeholders, %1 for the selected level and %2 for the total.

## Compatibility

After the pull, the local player sees a separate pin attached to the left index finger. It uses the equipped model’s existing meshes. The script recognizes the RGD-5, M67 and SafeClip layouts and leaves other layouts to the native animation.

Cookable grenades use their own `SOUND_THROWN` event. If the grenade has no such event, the stock M67 lever sound provides feedback. Mods that start separate release sounds outside this event may need integration.

The addon extends `player_main.agr` and adjusts the `ThrowFullbodyBN` pitch blend in `Locomotion.agf` during the underhand swing. The character graph keeps the base movement active. The grenade and recovery sets inherit the stock one-handed and unarmed sets. They use the unused `ThrowOverhand.Adj.ToErect` and `ThrowOverhand.Adj.ToProne` slots for the two right-arm clips. The latter is a slot name. Prone throws remain overhand.

`Grenade_Base` sets the minimum speed scale to 0.1 to allow light throws. This prefab limit also applies to AI. Other mods changing the same prefab field, character graph, animation instances, start node or throw handler may require integration.
