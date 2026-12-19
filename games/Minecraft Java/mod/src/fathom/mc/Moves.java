package fathom.mc;

final class Moves {
    private Moves() {
    }

    static void add() {
        Mods.add(new MovesAuto.InvWalk());
        Mods.add(new MovesAuto.Follow());
        Mods.add(new MovesAuto.AutoWalk());
        Mods.add(new MovesAuto.Sneak());
        Mods.add(new MovesRun.AutoSprint());
        Mods.add(new MovesWater.AutoSwim());
        Mods.add(new MovesRun.BunnyHop());
        Mods.add(new MovesRun.Parkour());
        Mods.add(new MovesGuard.NoSlowdown());
        Mods.add(new MovesFly.Flight());
        Mods.add(new MovesWater.AntiWaterPush());
        Mods.add(new MovesGuard.AntiEntityPush());
        Mods.add(new MovesRun.Speed());
        Mods.add(new MovesGuard.SafeWalk());

        Mods.add(new MovesFly.CreativeFlight());
        Mods.add(new MovesFly.Jetpack());
        Mods.add(new MovesFly.Glide());
        Mods.add(new MovesFly.BoatFly());
        Mods.add(new MovesFly.ExtraElytra());
        Mods.add(new MovesFly.NoLevitation());
        Mods.add(new MovesRun.HighJump());
        Mods.add(new MovesRun.Step());
        Mods.add(new MovesRun.Spider());
        Mods.add(new MovesRun.FastLadder());
        Mods.add(new MovesWater.Jesus());
        Mods.add(new MovesWater.Dolphin());
        Mods.add(new MovesWater.Fish());
        Mods.add(new MovesGuard.NoWeb());
        Mods.add(new MovesGuard.SnowShoe());

        Mods.add(new MovesGuard.NoFall());
        Mods.add(new MovesGuard.AntiHunger());
        MovesBlink.Blink blink = new MovesBlink.Blink();
        MovesBlink.Release release = new MovesBlink.Release();
        blink.release = release;
        Mods.add(blink);
        Mods.add(release);
    }
}
