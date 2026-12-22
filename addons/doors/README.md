# ACE Doors

ACE Doors adds **Adjust** to building doors that inherit the vanilla Door_Base prefab. Select it, hold the interaction key and scroll. Each tick changes the target by 5% of a full swing. The bar runs from fully closed (0%) to fully open (100%). Scrolling stops at both limits. Release to leave the door at the chosen opening.

The standard Open and Close actions remain available. Holding Adjust without scrolling leaves the door alone.

## Setup

Load ACE Doors on the server and clients. It requires only Arma Reforger. Use `addon.gproj` for release and `dev.gproj` for development. Do not load both builds or combine this addon with Gray’s Adjustable Doors. They edit the same base prefab.

This is a development contribution based on [ACE-Anvil PR #218](https://github.com/acemod/ACE-Anvil/pull/218). It is not an official Workshop release.

## How it works

The prefab adds a player adjustment action to the existing door context and a hidden instant action for AI traversal. The player action checks the native door action before allowing adjustment. It listens for SelectAction only during a local hold. The server sets the opening with the performing character’s replication ID. At 0% it restores the door’s closed state with `InitDoor(0)` so AI requests an open action after a gradual close. The door component handles replication.

Keep ACE_Doors_UseDoorAction first in additionalActions. During navigation, the engine checks the first registered action. With the continuous adjustment action first, the AI reaches the doorway but never performs the action. The instant action forwards execution to the existing SCR_DoorUserAction on the server. Permission checks never move the door. The addon leaves closing decisions to the game.

## Regression checks

1. Compare a closed door on a normal AI route with and without the addon. A patrol moving parallel to the wall should leave it closed. A patrol ordered through the doorway should open it and cross without player help. Repeat from both sides and with double doors.
2. Repeat with a partially open door. Check that a character can cross and that nearby unrelated doors stay still.
3. Check normal Open and Close. Press, hold and release Adjust without scrolling on closed, partially open and fully open doors. Check that neither the first press nor repeated holds change the opening. Then scroll in both directions past each limit, check that 50% is half open and cancel by moving away. Scrolling afterward should select actions normally.
4. Disable the native door action and verify that adjustment cannot bypass it.
5. Have a remote player adjust a door on a dedicated server. Verify the same opening on a second client and a late joiner. Switch users on the same door and confirm the next adjustment starts at its current position.
6. Move one player out of replication range. Change the door position, then bring the player back. Verify the opening and progress bar agree, and the first scroll moves one step from that position. Repeat with AI opening the door.
7. Check both labels in the string table editor and the action in game in a second language.
