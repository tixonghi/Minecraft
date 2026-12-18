package cc.leonware.internal;

import net.minecraft.client.gui.screens.inventory.InventoryScreen;
import net.minecraft.core.BlockPos;
import net.minecraft.network.protocol.game.ServerboundContainerClosePacket;
import net.minecraft.tags.FluidTags;
import net.minecraft.world.entity.EquipmentSlot;
import net.minecraft.world.entity.animal.sheep.Sheep;
import net.minecraft.world.entity.boss.enderdragon.EndCrystal;
import net.minecraft.world.entity.item.PrimedTnt;
import net.minecraft.world.entity.player.Player;
import net.minecraft.world.entity.projectile.arrow.ThrownTrident;
import net.minecraft.world.entity.vehicle.minecart.MinecartTNT;
import net.minecraft.world.inventory.ContainerInput;
import net.minecraft.world.item.ItemStack;
import net.minecraft.world.item.Items;
import net.minecraft.world.level.ClipContext;
import net.minecraft.world.phys.AABB;
import net.minecraft.world.phys.BlockHitResult;
import net.minecraft.world.phys.HitResult;
import net.minecraft.world.phys.Vec3;

public class AutoTotemModule extends GameModule {
    private static final String FALL = "Падение";
    private static final String OBSIDIAN = "Опасный обсидиан";
    private static final String CRYSTAL = "Кристалл";
    private static final String MACE = "Булава";
    private static final String SHEEP = "Овцы";
    private static final String ELYTRA = "Элитры";
    private static final String TNT_CART = "Вагонетка с ТНТ";
    private static final String TNT = "Горящий ТНТ";
    private static final String TRIDENT = "Трезубец";

    private final Options.Flag always = new Options.Flag(60);
    private final Options.Number health = new Options.Number(61);
    private final Options.Multiple takeOn = new Options.Multiple(
        62, FALL, OBSIDIAN, CRYSTAL, MACE, SHEEP, ELYTRA, TNT_CART, TNT, TRIDENT);
    private final Options.Number elytraHp = new Options.Number(63);
    private final Options.Number tntRad = new Options.Number(64);
    private final Options.Number tridentDist = new Options.Number(65);
    private final Options.Flag noSwapHead = new Options.Flag(66);
    private final Options.Number headHp = new Options.Number(67);
    private final Options.Flag goldenHp = new Options.Flag(68);
    private final Options.Flag retItem = new Options.Flag(69);
    private final Options.Flag noCd = new Options.Flag(70);
    private final Options.Flag bypass = new Options.Flag(71);
    private final Options.Number swapDelay = new Options.Number(72);
    private final Options.Flag saveEnch = new Options.Flag(73);

    private boolean swapPending = false;
    private int swapVersion = 0;
    private int returnSlot = -1;
    private boolean pendingReturn = false;
    private ItemStack savedOffhand = ItemStack.EMPTY;

    public AutoTotemModule() {
        super(8);
    }
    public void tick() {
        if (Mc.player() == null || Mc.world() == null || Mc.mc().gameMode == null)
            return;

        if (!canSwapInCurrentScreen())
            return;

        if (swapPending || SwapManager.getInstance().isSlowed())
            return;

        ItemStack off = Mc.player().getOffhandItem();
        boolean hasTotem = off.is(Items.TOTEM_OF_UNDYING);
        boolean need = shouldHaveTotem();

        if (need) {
            if (noCd.getValue() && totemOnCooldown())
                return;

            if (saveEnch.getValue() && hasTotem && isEnchantedTotem(off)) {
                int plain = findTotemSlot(false);
                if (plain >= 0) {
                    takeTotem(plain);
                    return;
                }
            }

            if (!hasTotem) {
                int slot = findPreferredTotemSlot();
                if (slot < 0)
                    return;
                takeTotem(slot);
            }
            return;
        }

        if (retItem.getValue() && pendingReturn && !always.getValue()) {
            returnPrevious();
        }
    }
    private boolean shouldHaveTotem() {
        var player = Mc.player();
        if (always.getValue())
            return true;

        float hp = Bridge.health(player, goldenHp.getValue());

        boolean wearingElytra =
            takeOn.isSelected(ELYTRA) && player.getItemBySlot(EquipmentSlot.CHEST).is(Items.ELYTRA);
        boolean holdingHead = takeOn.isSelected(CRYSTAL) && noSwapHead.getValue() &&
                              (player.getOffhandItem().is(Items.PLAYER_HEAD) ||
                               (pendingReturn && savedOffhand.is(Items.PLAYER_HEAD)));

        float threshold = (float)health.getValue();
        if (wearingElytra) {
            threshold = (float)elytraHp.getValue();
        } else if (holdingHead) {
            threshold = (float)headHp.getValue();
        }
        if (hp <= threshold)
            return true;

        if (takeOn.isSelected(FALL)) {
            double fallThr = hp < 4f ? 4.0 : 7.0;
            if (player.fallDistance > fallThr)
                return true;
        }
        if (takeOn.isSelected(OBSIDIAN) && obsidianThreat()) {
            if (!holdingHead || hp <= (float)headHp.getValue())
                return true;
        }
        if (takeOn.isSelected(CRYSTAL) && entityThreat(EndCrystal.class, 5.0)) {
            if (!holdingHead || hp <= (float)headHp.getValue())
                return true;
        }
        if (takeOn.isSelected(MACE) && maceThreat())
            return true;
        if (takeOn.isSelected(SHEEP) && entityThreat(Sheep.class, 3.0))
            return true;
        if (takeOn.isSelected(TNT_CART) && entityThreat(MinecartTNT.class, 10.0))
            return true;
        if (takeOn.isSelected(TNT) && entityThreat(PrimedTnt.class, tntRad.getValue()))
            return true;
        if (takeOn.isSelected(TRIDENT) && tridentThreat())
            return true;

        return false;
    }
    private boolean tridentThreat() {
        var player = Mc.player();
        if (player == null || Mc.world() == null)
            return false;
        double dist = tridentDist.getValue();
        double distSq = dist * dist;
        AABB box = player.getBoundingBox().inflate(dist);
        for (net.minecraft.world.entity.Entity e : Mc.world().getEntities(player, box)) {
            if (e instanceof ThrownTrident trident && trident.isAlive() && !trident.onGround()) {
                if (player.distanceToSqr(trident) <= distSq &&
                    isTridentThreatening(trident, player)) {
                    return true;
                }
            }
        }
        return false;
    }
    private boolean isTridentThreatening(ThrownTrident trident, Player player) {
        var world = Mc.world();
        if (world == null)
            return false;

        Vec3 tridentPos = trident.position();
        Vec3 vel = trident.getDeltaMovement();
        if (vel.lengthSqr() < 0.04)
            return false;

        Vec3 playerCenter = player.getBoundingBox().getCenter();
        Vec3 toPlayer = playerCenter.subtract(tridentPos);

        if (vel.dot(toPlayer) <= 0.0)
            return false;

        AABB dangerZone = player.getBoundingBox().inflate(1.6);
        if (dangerZone.contains(tridentPos)) {
            BlockHitResult los = world.clip(new ClipContext(tridentPos, player.getEyePosition(),
                                                            ClipContext.Block.COLLIDER,
                                                            ClipContext.Fluid.NONE, trident));
            return los == null || los.getType() != HitResult.Type.BLOCK;
        }

        Vec3 current = tridentPos;
        Vec3 motion = vel;
        int maxSteps = 35;

        for (int i = 0; i < maxSteps; i++) {
            Vec3 next = current.add(motion);

            BlockHitResult bhr = world.clip(new ClipContext(
                current, next, ClipContext.Block.COLLIDER, ClipContext.Fluid.NONE, trident));

            if (bhr != null && bhr.getType() == HitResult.Type.BLOCK) {
                return false;
            }

            if (dangerZone.contains(next) || dangerZone.clip(current, next).isPresent()) {
                return true;
            }

            if (next.distanceToSqr(playerCenter) < 4.0) {
                return true;
            }

            if (next.distanceToSqr(playerCenter) > current.distanceToSqr(playerCenter) + 25.0) {
                return false;
            }

            current = next;
            boolean inWater = world.getBlockState(BlockPos.containing(current))
                                  .getFluidState()
                                  .is(FluidTags.WATER);
            double drag = inWater ? 0.6 : 0.99;
            double grav = inWater ? 0.015 : 0.05;
            motion = motion.scale(drag).subtract(0.0, grav, 0.0);
        }

        return false;
    }
    private boolean obsidianThreat() {
        var player = Mc.player();
        if (!playerEnemyNearby(12.0))
            return false;

        double px = player.getX(), py = player.getY(), pz = player.getZ();
        int bx = player.getBlockX(), by = player.getBlockY(), bz = player.getBlockZ();
        int r = 5;
        var world = Mc.world();

        for (BlockPos pos :
             BlockPos.betweenClosed(bx - r, by - 2, bz - r, bx + r, by + 1, bz + r)) {
            if (!world.getBlockState(pos).is(net.minecraft.world.level.block.Blocks.OBSIDIAN))
                continue;

            BlockPos a1 = pos.above();
            BlockPos a2 = pos.above(2);
            if (!world.getBlockState(a1).isAir() || !world.getBlockState(a2).isAir())
                continue;

            double cx = pos.getX() + 0.5, cy = pos.getY() + 1.5, cz = pos.getZ() + 0.5;
            double dx = cx - px, dy = cy - py, dz = cz - pz;
            if (dx * dx + dy * dy + dz * dz > 36.0)
                continue;

            return true;
        }
        return false;
    }
    private boolean playerEnemyNearby(double radius) {
        var player = Mc.player();
        AABB box = player.getBoundingBox().inflate(radius);
        for (Player other : Mc.world().players()) {
            if (other == player || !other.isAlive())
                continue;
            if (box.intersects(other.getBoundingBox())) {
                if (!FriendManager.getInstance().isFriend(other.getName().getString()))
                    return true;
            }
        }
        return false;
    }
    private boolean maceThreat() {
        var player = Mc.player();
        AABB box = player.getBoundingBox().inflate(7.0);
        for (Player other : Mc.world().players()) {
            if (other == player || !other.isAlive())
                continue;
            if (box.intersects(other.getBoundingBox())) {
                if (FriendManager.getInstance().isFriend(other.getName().getString()))
                    continue;
                boolean hasMace =
                    other.getMainHandItem().is(Items.MACE) || other.getOffhandItem().is(Items.MACE);
                if (hasMace && other.getY() > player.getY())
                    return true;
            }
        }
        return false;
    }
    private boolean entityThreat(Class<? extends net.minecraft.world.entity.Entity> type,
                                 double radius) {
        var player = Mc.player();
        AABB box = player.getBoundingBox().inflate(radius);
        for (net.minecraft.world.entity.Entity e : Mc.world().getEntities(player, box)) {
            if (type.isInstance(e) && e.isAlive())
                return true;
        }
        return false;
    }
    private boolean totemOnCooldown() {
        return Mc.player().getCooldowns().isOnCooldown(new ItemStack(Items.TOTEM_OF_UNDYING));
    }
    private int findPreferredTotemSlot() {
        if (saveEnch.getValue()) {
            int plain = findTotemSlot(false);
            if (plain >= 0)
                return plain;
        }
        return findTotemSlot(null);
    }
    private int findTotemSlot(Boolean enchanted) {
        var inv = Mc.player().getInventory();
        for (int i = 0; i <= 35; i++) {
            ItemStack stack = inv.getItem(i);
            if (!stack.is(Items.TOTEM_OF_UNDYING))
                continue;
            if (enchanted == null)
                return i;
            if (enchanted == isEnchantedTotem(stack))
                return i;
        }
        return -1;
    }
    private static boolean isEnchantedTotem(ItemStack stack) {
        if (stack == null || stack.isEmpty() || !stack.is(Items.TOTEM_OF_UNDYING))
            return false;
        return stack.isEnchanted();
    }
    private static boolean isPlainTotem(ItemStack stack) {
        return stack != null && !stack.isEmpty() && stack.is(Items.TOTEM_OF_UNDYING) &&
            !stack.isEnchanted();
    }

    private void takeTotem(int invSlot) {
        int handlerSlot = invToHandler(invSlot);
        ItemStack oldOff = Mc.player().getOffhandItem();

        if (retItem.getValue() && !always.getValue() && !pendingReturn && !oldOff.isEmpty() &&
            !isPlainTotem(oldOff)) {
            savedOffhand = oldOff.copy();
            returnSlot = handlerSlot;
            pendingReturn = true;
        }

        swap(handlerSlot, false);
    }

    private void returnPrevious() {
        if (!pendingReturn) {
            clearReturnState();
            return;
        }

        ItemStack off = Mc.player().getOffhandItem();
        if (!off.is(Items.TOTEM_OF_UNDYING)) {
            clearReturnState();
            return;
        }

        int slot = resolveReturnHandlerSlot();
        if (slot < 0) {
            clearReturnState();
            return;
        }

        swap(slot, true);
    }
    private int resolveReturnHandlerSlot() {
        if (returnSlot >= 0) {
            ItemStack at = stackAtHandler(returnSlot);
            if (isReturnCandidate(at))
                return returnSlot;
        }

        var inv = Mc.player().getInventory();
        for (int i = 0; i <= 35; i++) {
            ItemStack stack = inv.getItem(i);
            if (matchesSaved(stack))
                return invToHandler(i);
        }

        for (int i = 0; i <= 35; i++) {
            ItemStack stack = inv.getItem(i);
            if (softMatchesSaved(stack))
                return invToHandler(i);
        }

        if (!savedOffhand.isEmpty() && savedOffhand.is(Items.TOTEM_OF_UNDYING) &&
            isEnchantedTotem(savedOffhand)) {
            int ench = findTotemSlot(true);
            if (ench >= 0)
                return invToHandler(ench);
        }

        return -1;
    }
    private boolean isReturnCandidate(ItemStack stack) {
        if (stack == null || stack.isEmpty())
            return false;
        return matchesSaved(stack) || softMatchesSaved(stack);
    }
    private boolean matchesSaved(ItemStack stack) {
        if (stack == null || stack.isEmpty() || savedOffhand.isEmpty())
            return false;
        return ItemStack.isSameItemSameComponents(stack, savedOffhand);
    }
    private boolean softMatchesSaved(ItemStack stack) {
        if (stack == null || stack.isEmpty() || savedOffhand.isEmpty())
            return false;
        if (!ItemStack.isSameItem(stack, savedOffhand))
            return false;
        if (stack.is(Items.TOTEM_OF_UNDYING)) {
            return isEnchantedTotem(stack) == isEnchantedTotem(savedOffhand);
        }
        return true;
    }

    private ItemStack stackAtHandler(int handlerSlot) {
        var handler = Mc.player().inventoryMenu;
        if (handlerSlot < 0 || handlerSlot >= handler.slots.size())
            return ItemStack.EMPTY;
        return handler.getSlot(handlerSlot).getItem();
    }
    private static int invToHandler(int invSlot) {
        return invSlot <= 8 ? invSlot + 36 : invSlot;
    }

    private void clearReturnState() {
        pendingReturn = false;
        returnSlot = -1;
        savedOffhand = ItemStack.EMPTY;
    }

    private boolean canSwapInCurrentScreen() {
        var screen = Mc.mc().gui.screen();
        return screen == null || screen instanceof InventoryScreen;
    }

    private void swap(int handlerSlot, boolean clearAfter) {
        var scheduledPlayer = Mc.player();
        var scheduledWorld = Mc.world();
        int version = swapVersion;
        Runnable action = () -> {
            if (version != swapVersion)
                return;
            swapPending = false;
            if (!isEnabled() || Mc.player() != scheduledPlayer || Mc.world() != scheduledWorld ||
                Mc.mc().gameMode == null || !canSwapInCurrentScreen()) {
                clearReturnState();
                return;
            }
            ItemStack off = scheduledPlayer.getOffhandItem();
            if (clearAfter) {
                if (shouldHaveTotem())
                    return;
                if (!off.is(Items.TOTEM_OF_UNDYING)) {
                    clearReturnState();
                    return;
                }
            } else {
                if (!shouldHaveTotem() || (noCd.getValue() && totemOnCooldown()))
                    return;
                if (off.is(Items.TOTEM_OF_UNDYING) &&
                    (!saveEnch.getValue() || !isEnchantedTotem(off)))
                    return;
            }
            int slot = clearAfter ? resolveReturnHandlerSlot() : handlerSlot;
            if (slot < 0 || (clearAfter ? !isReturnCandidate(stackAtHandler(slot))
                                        : !stackAtHandler(slot).is(Items.TOTEM_OF_UNDYING))) {
                if (clearAfter)
                    clearReturnState();
                return;
            }
            Bridge.containerInput(scheduledPlayer.inventoryMenu.containerId, slot, 40,
                                  ContainerInput.SWAP, scheduledPlayer);
            Bridge.closeInventory(scheduledPlayer.inventoryMenu.containerId);
            if (clearAfter)
                clearReturnState();
        };
        if (bypass.getValue()) {
            swapPending = true;
            long delayMs = Math.max(1L, swapDelay.getInt());
            long totalMs = Math.max(delayMs + 15L, 20L);
            SwapManager.getInstance().schedule(totalMs, delayMs, action, this);
        } else {
            action.run();
        }
    }

    @Override
    public void onDisable() {
        swapVersion++;
        swapPending = false;
        clearReturnState();
    }
}
