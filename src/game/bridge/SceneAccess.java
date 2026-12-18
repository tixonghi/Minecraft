package cc.leonware.internal;

import com.mojang.blaze3d.platform.InputConstants;
import java.lang.invoke.MethodHandle;
import java.lang.invoke.MethodHandles;
import java.lang.invoke.MethodType;
import java.lang.invoke.VarHandle;
import java.util.ArrayList;
import java.util.Comparator;
import net.minecraft.client.CameraType;
import net.minecraft.client.KeyMapping;
import net.minecraft.client.gui.screens.inventory.AbstractContainerScreen;
import net.minecraft.client.player.ClientInput;
import net.minecraft.client.player.LocalPlayer;
import net.minecraft.client.player.RemotePlayer;
import net.minecraft.core.BlockPos;
import net.minecraft.core.Direction;
import net.minecraft.world.InteractionHand;
import net.minecraft.world.entity.Entity;
import net.minecraft.world.entity.LivingEntity;
import net.minecraft.world.entity.item.ItemEntity;
import net.minecraft.world.entity.player.Input;
import net.minecraft.world.entity.player.Player;
import net.minecraft.world.level.block.*;
import net.minecraft.world.phys.BlockHitResult;
import net.minecraft.world.phys.Vec2;
import net.minecraft.world.phys.Vec3;
import net.minecraft.world.scores.DisplaySlot;
import org.lwjgl.glfw.GLFW;

final class SceneAccess {
    private static final VarHandle moveVector;
    private static final MethodHandle portalEffect;
    private static RemotePlayer camera;
    private static Entity previousCamera;
    private static LocalPlayer owner;
    private static CameraType cameraType;
    private static boolean originalGravity;
    private static boolean frozen;
    private static Vec3 anchor;
    private static boolean inventoryApplied;
    private static net.minecraft.client.renderer.texture.DynamicTexture hitTexture;
    private static int[] originalHitPixels;
    private static long hitTint = -1;

    static void hitColor(long color) {
        var overlay = Mc.mc().gameRenderer.overlayTexture();
        try {
            var field = overlay.getClass().getDeclaredField("texture");
            field.setAccessible(true);
            var texture = (net.minecraft.client.renderer.texture.DynamicTexture)field.get(overlay);
            if (texture != hitTexture) {
                hitTexture = texture;
                originalHitPixels = null;
                hitTint = -1;
            }
            if (color == hitTint)
                return;
            var image = texture.getPixels();
            if (image == null)
                return;
            if (originalHitPixels == null && color != -1) {
                originalHitPixels = new int[128];
                for (int y = 0; y < 8; ++y)
                    for (int x = 0; x < 16; ++x)
                        originalHitPixels[y * 16 + x] = image.getPixel(x, y);
            }
            if (originalHitPixels == null)
                return;
            for (int y = 0; y < 8; ++y)
                for (int x = 0; x < 16; ++x)
                    image.setPixel(x, y, color == -1 ? originalHitPixels[y * 16 + x] : (int)color);
            texture.upload();
            hitTint = color;
            if (color == -1)
                originalHitPixels = null;
        } catch (ReflectiveOperationException error) {
            throw new IllegalStateException(error);
        }
    }

    static {
        try {
            moveVector = MethodHandles.privateLookupIn(ClientInput.class, MethodHandles.lookup())
                             .findVarHandle(ClientInput.class, "moveVector", Vec2.class);
            portalEffect = MethodHandles.privateLookupIn(LocalPlayer.class, MethodHandles.lookup())
                               .findVirtual(LocalPlayer.class, "handlePortalTransitionEffect",
                                            MethodType.methodType(void.class, boolean.class));
        } catch (ReflectiveOperationException error) {
            throw new ExceptionInInitializerError(error);
        }
    }

    static boolean active() {
        return camera != null && owner == Mc.player() && camera.level() == Mc.world();
    }

    private static KeyMapping[] keys() {
        var options = Mc.options();
        return new KeyMapping[] {options.keyUp,    options.keyDown, options.keyLeft,
                                 options.keyRight, options.keyJump, options.keyShift,
                                 options.keySprint};
    }

    private static boolean raw(KeyMapping binding) {
        if (binding.isUnbound())
            return false;
        var input = InputConstants.getKey(binding.saveString());
        return switch (input.getType()) {
            case KEYSYM -> InputConstants.isKeyDown(Mc.mc().getWindow(), input.getValue());
            case MOUSE ->
                GLFW.glfwGetMouseButton(Mc.mc().getWindow().handle(), input.getValue()) ==
                    GLFW.GLFW_PRESS;
            default -> false;
        };
    }

    static double[] frame() {
        var player = Mc.player();
        if (player == null || Mc.world() == null)
            return new double[0];
        int pressed = 0;
        KeyMapping[] bindings = keys();
        for (int index = 0; index < bindings.length; ++index)
            if (raw(bindings[index]))
                pressed |= 1 << index;
        int arrows = 0;
        int[] codes = {GLFW.GLFW_KEY_LEFT, GLFW.GLFW_KEY_RIGHT, GLFW.GLFW_KEY_UP,
                       GLFW.GLFW_KEY_DOWN};
        for (int index = 0; index < codes.length; ++index)
            if (InputConstants.isKeyDown(Mc.mc().getWindow(), codes[index]))
                arrows |= 1 << index;
        var eyes = player.getEyePosition();
        Entity view = active() ? camera : player;
        return new double[] {player.tickCount,
                             Mc.mc().gui.screen() instanceof AbstractContainerScreen ? 1 : 0,
                             Mc.mc().gui.screen() == null ? 0 : 1,
                             pressed,
                             Mc.options().keyUse.isDown() ? 1 : 0,
                             eyes.x,
                             eyes.y,
                             eyes.z,
                             view.getYRot(),
                             view.getXRot(),
                             player.getX(),
                             player.getY(),
                             player.getZ(),
                             player.isAlive() && !player.isSpectator() ? 1 : 0,
                             SwapManager.getInstance().isSlowed() ? 1 : 0,
                             arrows,
                             player.input.getMoveVector().lengthSquared() > 0 ||
                                     player.isSprinting() || Mc.options().keyJump.isDown()
                                 ? 1
                                 : 0};
    }

    static void action(int operation, double[] values) {
        var player = Mc.player();
        switch (operation) {
        case 1 -> {
            resetCamera();
            if (player == null || Mc.world() == null)
                return;
            owner = player;
            previousCamera = Mc.mc().getCameraEntity();
            cameraType = Mc.options().getCameraType();
            originalGravity = player.isNoGravity();
            anchor = player.position();
            camera = new RemotePlayer(Mc.world(), player.getGameProfile());
            camera.setId(Integer.MIN_VALUE + 73);
            camera.setPos(player.getX(), player.getY(), player.getZ());
            camera.setYRot(player.getYRot());
            camera.setXRot(player.getXRot());
            camera.setPose(player.getPose());
            camera.yHeadRot = camera.yHeadRotO = player.getYRot();
            camera.setOldPosAndRot();
            camera.noPhysics = true;
            camera.setNoGravity(true);
            Mc.options().setCameraType(CameraType.FIRST_PERSON);
            Mc.mc().setCameraEntity(camera);
        }
        case 2 -> {
            if (active()) {
                camera.tickCount = player.tickCount;
                camera.setOldPosAndRot();
                camera.yHeadRotO = camera.yHeadRot;
                camera.setPos(camera.getX() + values[0], camera.getY() + values[1],
                              camera.getZ() + values[2]);
            }
        }
        case 3 -> {
            if (active()) {
                boolean freeze = values[0] != 0;
                if (freeze && !frozen)
                    anchor = player.position();
                frozen = freeze;
                player.setNoGravity(freeze || originalGravity);
                if (freeze) {
                    player.setDeltaMovement(Vec3.ZERO);
                    player.setPos(anchor.x, anchor.y, anchor.z);
                    player.fallDistance = 0;
                }
            }
        }
        case 4 -> resetCamera();
        case 5 -> {
            boolean apply = values[0] != 0;
            if (apply && !SwapManager.getInstance().isSlowed()) {
                KeyMapping[] bindings = keys();
                for (int index = 0; index < 5; ++index)
                    if (bindings[index].saveString().startsWith("key.keyboard."))
                        bindings[index].setDown(raw(bindings[index]));
                bindings[5].setDown(values[1] != 0 && raw(bindings[5]));
                inventoryApplied = true;
            } else if (!apply && inventoryApplied) {
                for (KeyMapping binding : keys())
                    binding.setDown(Mc.mc().gui.screen() == null && !Bridge.menuOpen &&
                                    raw(binding));
                inventoryApplied = false;
            }
            if (apply && player != null && values[2] != 0) {
                int arrows = (int)values[3];
                player.setYRot(player.getYRot() +
                               (((arrows & 2) != 0 ? 1 : 0) - ((arrows & 1) != 0 ? 1 : 0)) *
                                   (float)values[2]);
                player.setXRot(Math.clamp(
                    player.getXRot() + (((arrows & 8) != 0 ? 1 : 0) - ((arrows & 4) != 0 ? 1 : 0)) *
                                           (float)values[2],
                    -90f, 90f));
            }
        }
        case 6 -> {
            if (player != null) {
                player.input.keyPresses = Input.EMPTY;
                moveVector.set(player.input, Vec2.ZERO);
                player.setSprinting(false);
            }
        }
        case 7 -> SwapManager.getInstance().reserveOwner(2, values[0] != 0, true);
        case 8 -> hitColor((long)values[0]);
        default -> throw new IllegalArgumentException();
        }
    }

    private static void resetCamera() {
        if (camera == null)
            return;
        boolean same = owner == Mc.player() && owner.level() == Mc.world();
        if (owner != null && frozen)
            owner.setNoGravity(originalGravity);
        if (Mc.mc().getCameraEntity() == camera)
            Mc.mc().setCameraEntity(same && previousCamera != null &&
                                            previousCamera.level() == Mc.world()
                                        ? previousCamera
                                        : Mc.player());
        if (cameraType != null)
            Mc.options().setCameraType(cameraType);
        if (same) {
            for (KeyMapping key : keys())
                key.setDown(Mc.mc().gui.screen() == null && !Bridge.menuOpen && raw(key));
        }
        camera = null;
        owner = null;
        previousCamera = null;
        cameraType = null;
        anchor = null;
        frozen = false;
    }

    static void reset() {
        if (!Mc.mc().isSameThread()) {
            Mc.mc().submit(SceneAccess::reset).join();
            return;
        }
        resetCamera();
        hitColor(-1);
        action(5, new double[] {0, 0, 0, 0});
        SwapManager.getInstance().reserveOwner(2, false, false);
    }

    static void turn(Object value, double yaw, double pitch) {
        if (active() && value == owner) {
            camera.turn(yaw, pitch);
            camera.yHeadRot = camera.yHeadRotO = camera.getYRot();
            camera.xRotO = camera.getXRot();
            return;
        }
        ((Entity)value).turn(yaw, pitch);
    }

    static void portal(Object value, boolean fromPortal) {
        if (fromPortal && Mc.mc().gui.screen() instanceof AbstractContainerScreen &&
            Bridge.dispatchFeature(null, null, 13) != 0)
            return;
        try {
            portalEffect.invokeExact((LocalPlayer)value, fromPortal);
        } catch (Throwable error) {
            throw new IllegalStateException(error);
        }
    }

    static double[] health(Object value) {
        LivingEntity entity = (LivingEntity)value;
        double scoreboard = Double.NaN;
        if (entity instanceof Player player && Mc.world() != null) {
            var scores = Mc.world().getScoreboard();
            var objective = scores.getDisplayObjective(DisplaySlot.BELOW_NAME);
            var score = objective == null ? null : scores.getPlayerScoreInfo(player, objective);
            if (score != null)
                scoreboard = score.value();
        }
        return new double[] {entity.getHealth(), entity.getAbsorptionAmount(), scoreboard};
    }

    private static int container(Block block) {
        if (block instanceof ChestBlock)
            return 1;
        if (block instanceof EnderChestBlock)
            return 2;
        if (block instanceof BarrelBlock)
            return 4;
        if (block instanceof ShulkerBoxBlock)
            return 8;
        if (block instanceof HopperBlock)
            return 16;
        if (block instanceof FurnaceBlock || block instanceof BlastFurnaceBlock ||
            block instanceof SmokerBlock)
            return 32;
        if (block instanceof DispenserBlock)
            return 64;
        return 0;
    }

    static double[] containers(double range, int mask) {
        var player = Mc.player();
        var world = Mc.world();
        if (player == null || world == null)
            return new double[0];
        if (Mc.mc().hitResult instanceof BlockHitResult hit &&
            (container(world.getBlockState(hit.getBlockPos()).getBlock()) & mask) != 0)
            return new double[0];
        int radius = (int)Math.ceil(range);
        int minX = ((int)Math.floor(player.getX()) - radius) >> 4;
        int maxX = ((int)Math.floor(player.getX()) + radius) >> 4;
        int minZ = ((int)Math.floor(player.getZ()) - radius) >> 4;
        int maxZ = ((int)Math.floor(player.getZ()) + radius) >> 4;
        ArrayList<Double> positions = new ArrayList<>();
        for (int x = minX; x <= maxX; ++x)
            for (int z = minZ; z <= maxZ; ++z) {
                var chunk = world.getChunkSource().getChunk(x, z, false);
                if (chunk == null)
                    continue;
                for (var entry : chunk.getBlockEntities().entrySet()) {
                    var pos = entry.getKey();
                    if ((container(entry.getValue().getBlockState().getBlock()) & mask) == 0)
                        continue;
                    if (player.getEyePosition().distanceToSqr(Vec3.atCenterOf(pos)) > range * range)
                        continue;
                    positions.add((double)pos.getX());
                    positions.add((double)pos.getY());
                    positions.add((double)pos.getZ());
                }
            }
        double[] result = new double[positions.size()];
        for (int index = 0; index < result.length; ++index)
            result[index] = positions.get(index);
        return result;
    }

    static void use(int x, int y, int z, int direction) {
        if (Mc.player() == null || Mc.world() == null || Mc.mc().gameMode == null || active())
            return;
        BlockPos pos = new BlockPos(x, y, z);
        Direction face = Direction.values()[direction];
        Vec3 hit = Vec3.atCenterOf(pos).add(face.getStepX() * .5, face.getStepY() * .5,
                                            face.getStepZ() * .5);
        Mc.mc().gameMode.useItemOn(Mc.player(), InteractionHand.MAIN_HAND,
                                   new BlockHitResult(hit, face, pos, false));
        Mc.player().swing(InteractionHand.MAIN_HAND);
    }

    static Object[] items() {
        var world = Mc.world();
        Entity view = Mc.mc().getCameraEntity();
        if (world == null || view == null)
            return new Object[0];
        var nearest = new java.util.PriorityQueue<ItemEntity>(
            Comparator.comparingDouble((ItemEntity item) -> item.distanceToSqr(view)).reversed());
        for (Entity entity : world.entitiesForRendering()) {
            if (!(entity instanceof ItemEntity item) || !item.isAlive() ||
                item.distanceToSqr(view) > 4096)
                continue;
            nearest.offer(item);
            if (nearest.size() > 192)
                nearest.poll();
        }
        var result = nearest.toArray(new ItemEntity[0]);
        java.util.Arrays.sort(result, Comparator.comparingDouble(item -> item.distanceToSqr(view)));
        return result;
    }

    static String itemName(Object value) {
        var stack = ((ItemEntity)value).getItem();
        return stack.getHoverName().getString() +
            (stack.getCount() > 1 ? " ×" + stack.getCount() : "");
    }
}
