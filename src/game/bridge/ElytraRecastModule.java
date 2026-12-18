package cc.leonware.internal;

import com.mojang.blaze3d.platform.InputConstants;
import java.util.concurrent.ThreadLocalRandom;
import net.minecraft.world.entity.EquipmentSlot;
import net.minecraft.world.item.Items;

final class ElytraRecastModule extends GameModule {
    private int groundTicks;
    private int jump;
    private boolean grounded;
    private boolean controlled;

    ElytraRecastModule() {
        super(16);
    }

    public void tick() {
        var player = Mc.player();
        if (player == null || Bridge.menuOpen || Mc.mc().gui.screen() != null
            || SwapManager.getInstance().isSlowed()) {
            releaseJump();
            return;
        }
        if (player.onGround()) {
            if (!grounded)
                groundTicks = ThreadLocalRandom.current().nextInt(2);
            grounded = true;
            jump = 0;
            releaseJump();
            return;
        }
        grounded = false;
        if (groundTicks > 0) {
            groundTicks--;
            return;
        }
        var chest = player.getItemBySlot(EquipmentSlot.CHEST);
        if (player.isFallFlying() || !chest.is(Items.ELYTRA)
            || (chest.getMaxDamage() > 0 && chest.getDamageValue() >= chest.getMaxDamage() - 1)) {
            jump = 0;
            releaseJump();
            return;
        }
        controlled = true;
        Mc.options().keyJump.setDown(jump == 1);
        jump = (jump + 1) % 3;
    }

    private void releaseJump() {
        if (!controlled)
            return;
        controlled = false;
        var input = InputConstants.getKey(Mc.options().keyJump.saveString());
        boolean down = switch (input.getType()) {
            case KEYSYM -> InputConstants.isKeyDown(Mc.mc().getWindow(), input.getValue());
            case MOUSE ->
                org.lwjgl.glfw.GLFW.glfwGetMouseButton(
                    Mc.mc().getWindow().handle(), input.getValue())
                    == org.lwjgl.glfw.GLFW.GLFW_PRESS;
            default -> false;
        };
        Mc.options().keyJump.setDown(!Bridge.menuOpen && Mc.mc().gui.screen() == null && down);
    }

    public void onDisable() {
        releaseJump();
        groundTicks = 0;
        jump = 0;
        grounded = false;
    }
}
