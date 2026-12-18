package cc.leonware.internal;

import net.minecraft.network.protocol.game.ServerboundSetCarriedItemPacket;
import net.minecraft.world.item.Item;

final class InvUtil {
    static int toHandlerSlot(int slot) {
        return slot <= 8 ? slot + 36 : slot;
    }
    static int farthestHotbarSlot(int selected) {
        return 8 - selected >= selected ? 8 : 0;
    }
    static int findItemHotbar(Item item) {
        return find(item, 0, 8);
    }
    static int findItemInventory(Item item) {
        return find(item, 9, 35);
    }
    private static int find(Item item, int first, int last) {
        var player = Mc.player();
        if (player == null)
            return -1;
        for (int slot = first; slot <= last; slot++)
            if (player.getInventory().getItem(slot).is(item))
                return slot;
        return -1;
    }
    static void packetSelectSlot(int slot) {
        if (Mc.player() != null)
            Mc.player().connection.send(
                new ServerboundSetCarriedItemPacket(Math.clamp(slot, 0, 8)));
    }
}
