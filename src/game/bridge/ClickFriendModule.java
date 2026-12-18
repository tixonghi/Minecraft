package cc.leonware.internal;

import net.minecraft.client.player.LocalPlayer;
import net.minecraft.world.entity.Entity;
import net.minecraft.world.entity.player.Player;
import net.minecraft.world.phys.EntityHitResult;
import net.minecraft.world.phys.HitResult;
import org.lwjgl.glfw.GLFW;

public final class ClickFriendModule extends GameModule {
    private final Options.Key friendBind = new Options.Key(80);

    private boolean pressedLast;

    public ClickFriendModule() {
        super(13);
    }

    @Override
    public void onDisable() {
        pressedLast = false;
    }
    public void tick() {
        if (Mc.player() == null || Mc.world() == null) {
            pressedLast = false;
            return;
        }
        if (Bridge.menuOpen || Mc.mc().gui.screen() != null) {
            pressedLast = false;
            return;
        }
        if (!friendBind.isBound()) {
            pressedLast = false;
            return;
        }

        boolean down = isPressed(friendBind.getKey());
        if (Options.justPressed(friendBind.getKey(), pressedLast)) {
            tryToggleFriend();
        }
        pressedLast = down;
    }

    private void tryToggleFriend() {
        Player target = resolveTargetedPlayer();
        if (target == null)
            return;

        String name = target.getName().getString();
        if (name == null || name.isEmpty())
            return;

        FriendManager friends = FriendManager.getInstance();
        if (friends.isFriend(name)) {
            friends.remove(name);
            Bridge.notice("Друг удалён: " + name);
        } else {
            friends.add(name);
            Bridge.notice("Друг добавлен: " + name);
        }
    }

    private Player resolveTargetedPlayer() {
        Entity targeted = Mc.mc().crosshairPickEntity;
        if (targeted instanceof Player player && isOtherPlayer(player)) {
            return player;
        }

        HitResult hit = Mc.mc().hitResult;
        if (hit instanceof EntityHitResult entityHit) {
            Entity entity = entityHit.getEntity();
            if (entity instanceof Player player && isOtherPlayer(player)) {
                return player;
            }
        }
        return null;
    }

    private static boolean isOtherPlayer(Player player) {
        LocalPlayer self = Mc.player();
        return self != null && player != self;
    }

    private static boolean isPressed(int bind) {
        return !Bridge.menuOpen && Options.pressed(bind);
    }
}
