# dd2coop discovery probe

A REFramework Lua script that dumps the DD2 type/method names `engine.cpp` needs,
so we can fill the `VERIFY ON BOX` stubs with exact calls instead of guesses.

## Run it

1. Copy `dd2_probe.lua` to `<DD2>\reframework\autorun\dd2_probe.lua`.
2. Launch DD2, load a save so you're **in control of your Arisen**.
3. Open the REFramework menu (Insert key by default) → **Script Generated UI** →
   expand **dd2coop probe**.
4. Click **Run scan**. It writes `<DD2>\reframework\data\dd2coop_probe.json`.

## Then

Send me `dd2coop_probe.json`. I'm looking for, in the candidate dumps, a method
that returns the player — something like `get_ManualPlayer`, `get_Arisen`,
`get_MasterCharacter`, `get_Player`. When you spot it:

- Put its singleton in the **singleton** box (e.g. `app.CharacterManager`) and the
  method in the **method** box (e.g. `get_ManualPlayer`), then click
  **Resolve + probe transform**. That re-writes the JSON with the player's
  Transform getters/setters, a live position sample, and its component list
  (where the motion/animation component shows up).

If my candidate list misses the right manager, open **Object Explorer →
Singletons**, copy any real name into the **singleton** box, and click **Dump
singleton**. Every dump appends to the same JSON.

From that JSON I'll write the real `sample_local_avatar` / `apply_remote_avatar` /
`claim_remote_pawn` bodies. The probe never calls anything destructive — only
getters and reflection — and guards every call, so it won't crash the game.
