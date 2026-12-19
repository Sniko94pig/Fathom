package fathom.mc;

final class Others {
    private Others() {
    }

    static void add() {
        Mods.add(new OthersItems.AutoDrop());
        Mods.add(new OthersItems.AutoEat());
        Mods.add(new OthersItems.AutoSteal());
        Mods.add(new OthersItems.AutoSwitch());
        Mods.add(new OthersItems.Restock());
        Mods.add(new OthersMake.ItemGenerator());
        Mods.add(new OthersMake.KillPotion());
        Mods.add(new OthersMake.TrollPotion());
        Mods.add(new OthersMake.OpItems());
        Mods.add(new OthersChat.AntiSpam());
        Mods.add(new OthersChat.FancyChat());
        Mods.add(new OthersChat.InfiniChat());
        Mods.add(new OthersChat.MassTpa());
        Mods.add(new OthersFun.Derp());
        Mods.add(new OthersFun.HeadRoll());
        Mods.add(new OthersFun.Lsd());
        Mods.add(new OthersFun.Twerk());
        Mods.add(new OthersFun.Rainbow());
        Mods.add(new OthersFun.SkinDerp());
        Mods.add(new OthersFun.Tired());
        Mods.add(new OthersHelp.AutoFish());
        Mods.add(new OthersHelp.AutoLibrarian());
        Mods.add(new OthersHelp.FeedAura());
        Mods.add(new OthersHelp.AntiAfk());
        Mods.add(new OthersServer.AutoReconnect());
        Mods.add(new OthersServer.PortalGui());
        Mods.add(new OthersServer.Reach());
        Mods.add(new OthersServer.Throw());
        Mods.add(new OthersServer.Timer());
        Mods.add(new OthersServer.Panic());
    }
}
