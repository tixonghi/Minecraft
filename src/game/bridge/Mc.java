package cc.leonware.internal;

import net.minecraft.client.Minecraft;
import net.minecraft.client.Options;
import net.minecraft.client.multiplayer.ClientLevel;
import net.minecraft.client.player.LocalPlayer;

final class Mc {
    static Minecraft mc() {
        return Minecraft.getInstance();
    }
    static LocalPlayer player() {
        return mc().player;
    }
    static ClientLevel world() {
        return mc().level;
    }
    static Options options() {
        return mc().options;
    }
}
