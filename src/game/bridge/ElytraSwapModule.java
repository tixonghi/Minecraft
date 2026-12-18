package cc.leonware.internal;

import java.util.HashSet;
import java.util.Set;
import net.minecraft.client.player.LocalPlayer;
import net.minecraft.core.component.DataComponents;
import net.minecraft.world.InteractionHand;
import net.minecraft.world.entity.EquipmentSlot;
import net.minecraft.world.inventory.ContainerInput;
import net.minecraft.world.item.ItemStack;
import net.minecraft.world.item.Items;
import org.lwjgl.glfw.GLFW;

public class ElytraSwapModule extends GameModule {
    private static ElytraSwapModule INSTANCE;

    private final Options.Key swapBind = new Options.Key(86);
    private final Options.Key fireworkBind = new Options.Key(87);
    private final Options.Flag legitFirework = new Options.Flag(88);
    private final Options.Number delay = new Options.Number(89);

    private final Set<Integer> pressedLast = new HashSet<>();

    private ItemStack preferredChest = ItemStack.EMPTY;
    private ItemStack preferredElytra = ItemStack.EMPTY;

    private enum FireworkPhase { IDLE, WAIT_USE, WAIT_RESTORE }

    private FireworkPhase fireworkPhase = FireworkPhase.IDLE;
    private int fwPrevHotbar = -1;
    private int fwInvHandler = -1;
    private int fwInvHotbar = -1;
    private boolean fwLegit = true;
    private boolean fwSkipPhaseTick = false;
    private boolean fwBusy = false;
    private java.lang.ref.WeakReference<LocalPlayer> preparedPlayer =
        new java.lang.ref.WeakReference<>(null);
    private java.lang.ref
        .WeakReference<net.minecraft.client.multiplayer.ClientLevel> preparedWorld =
        new java.lang.ref.WeakReference<>(null);

    public ElytraSwapModule() {
        super(15);
        INSTANCE = this;
    }

    public static ElytraSwapModule getInstance() {
        return INSTANCE;
    }

    public static boolean isWearingElytra() {
        LocalPlayer player = Mc.player();
        if (player == null)
            return false;
        return player.getItemBySlot(EquipmentSlot.CHEST).is(Items.ELYTRA);
    }

    public boolean swapToChestplate() {
        LocalPlayer player = Mc.player();
        if (player == null || Mc.mc().gameMode == null)
            return false;
        ItemStack chest = player.getItemBySlot(EquipmentSlot.CHEST);
        if (!chest.is(Items.ELYTRA))
            return false;
        if (!chest.isEmpty())
            preferredElytra = chest.copy();
        int slot = findPreferredOrBestChest();
        if (slot < 0)
            return false;
        swapArmorWithInv(slot);
        return true;
    }

    public boolean swapToChestplateWithDelay(long delayMs) {
        LocalPlayer player = Mc.player();
        if (player == null || Mc.mc().gameMode == null)
            return false;
        ItemStack chest = player.getItemBySlot(EquipmentSlot.CHEST);
        if (!chest.is(Items.ELYTRA))
            return false;
        if (!chest.isEmpty())
            preferredElytra = chest.copy();
        int slot = findPreferredOrBestChest();
        if (slot < 0)
            return false;

        long d = Math.max(1L, delayMs);
        final int invSlot = slot;
        SwapManager.getInstance().schedule(d + 15L, d, () -> swapArmorWithInvSync(invSlot), this);
        return true;
    }

    private void swapArmorWithInvSync(int invSlot) {
        LocalPlayer player = Mc.player();
        if (player == null || Mc.mc().gameMode == null)
            return;
        int sync = player.inventoryMenu.containerId;
        int from = toHandlerSlot(invSlot);
        int chestSlot = 6;
        Bridge.containerInput(sync, from, 0, ContainerInput.PICKUP, player);
        Bridge.containerInput(sync, chestSlot, 0, ContainerInput.PICKUP, player);
        if (!player.containerMenu.getCarried().isEmpty()) {
            Bridge.containerInput(sync, from, 0, ContainerInput.PICKUP, player);
        }
    }
    public void tick() {
        if (Mc.player() == null || Mc.world() == null)
            return;

        if (fireworkPhase != FireworkPhase.IDLE) {
            tickFireworkPhase();
        }

        if (Bridge.menuOpen || Mc.mc().gui.screen() != null) {
            pressedLast.clear();
            return;
        }
        if (fireworkPhase != FireworkPhase.IDLE || fwBusy)
            return;

        var window = Mc.mc().getWindow();
        Set<Integer> now = new HashSet<>();

        pollBind(window, swapBind, now, this::doElytraSwap);
        pollBind(window, fireworkBind, now, this::doFirework);

        pressedLast.clear();
        pressedLast.addAll(now);
    }

    private void pollBind(com.mojang.blaze3d.platform.Window window, Options.Key bind,
        Set<Integer> now, Runnable action) {
        if (!bind.isBound())
            return;
        int key = bind.getKey();
        if (Options.pressed(key))
            now.add(key);
        if (Options.justPressed(key, pressedLast.contains(key)))
            action.run();
    }

    private static boolean isPressed(com.mojang.blaze3d.platform.Window window, int bind) {
        if (bind >= GLFW.GLFW_MOUSE_BUTTON_LEFT && bind <= GLFW.GLFW_MOUSE_BUTTON_8) {
            return GLFW.glfwGetMouseButton(window.handle(), bind) == GLFW.GLFW_PRESS;
        }
        return com.mojang.blaze3d.platform.InputConstants.isKeyDown(window, bind);
    }

    private void doElytraSwap() {
        LocalPlayer player = Mc.player();
        if (player == null || Mc.mc().gameMode == null || SwapManager.getInstance().isSlowed())
            return;

        ItemStack chest = player.getItemBySlot(EquipmentSlot.CHEST);
        boolean wearingElytra = chest.is(Items.ELYTRA);

        if (wearingElytra) {
            if (!chest.isEmpty())
                preferredElytra = chest.copy();
            int slot = findPreferredOrBestChest();
            if (slot < 0)
                return;
            swapArmorWithInv(slot);
        } else {
            if (isChestplate(chest) && !chest.isEmpty())
                preferredChest = chest.copy();
            int slot = findPreferredOrBestElytra();
            if (slot < 0)
                return;
            swapArmorWithInv(slot);
        }
    }

    private void doFirework() {
        LocalPlayer player = Mc.player();
        if (player == null || Mc.mc().gameMode == null)
            return;
        if (fireworkPhase != FireworkPhase.IDLE || fwBusy)
            return;
        if (!player.isFallFlying())
            return;

        int invSlot = findFireworkInvSlot();
        if (invSlot < 0)
            return;

        int prevHotbar = player.getInventory().getSelectedSlot();
        boolean legit = legitFirework.getValue();

        if (invSlot <= 8) {
            startFireworkHotbar(invSlot, prevHotbar, legit);
            return;
        }

        startFireworkInventory(invSlot, prevHotbar, legit);
    }

    private void startFireworkHotbar(int hotbarSlot, int prevHotbar, boolean legit) {
        fwBusy = true;
        Runnable action = () -> {
            LocalPlayer player = Mc.player();
            if (player == null || Mc.mc().gameMode == null || !player.isFallFlying()) {
                resetFireworkState();
                return;
            }
            preparedPlayer = new java.lang.ref.WeakReference<>(player);
            preparedWorld = new java.lang.ref.WeakReference<>(Mc.world());
            fwPrevHotbar = prevHotbar;
            fwInvHandler = -1;
            fwInvHotbar = -1;
            fwLegit = legit;
            selectHotbar(hotbarSlot, legit);
            fireworkPhase = FireworkPhase.WAIT_USE;
            fwSkipPhaseTick = true;
        };
        runMaybeDelayed(action);
    }

    private void startFireworkInventory(int invSlot, int prevHotbar, boolean legit) {
        fwBusy = true;
        Runnable action = () -> {
            LocalPlayer player = Mc.player();
            if (player == null || Mc.mc().gameMode == null || !player.isFallFlying()) {
                resetFireworkState();
                return;
            }

            int sync = player.inventoryMenu.containerId;
            int handler = toHandlerSlot(invSlot);
            int targetHotbar = farthestHotbarSlot(prevHotbar);

            Bridge.containerInput(sync, handler, targetHotbar, ContainerInput.SWAP, player);
            preparedPlayer = new java.lang.ref.WeakReference<>(player);
            preparedWorld = new java.lang.ref.WeakReference<>(Mc.world());
            fwPrevHotbar = prevHotbar;
            fwInvHandler = handler;
            fwInvHotbar = targetHotbar;
            fwLegit = legit;
            selectHotbar(targetHotbar, legit);
            fireworkPhase = FireworkPhase.WAIT_USE;
            fwSkipPhaseTick = true;
            fwBusy = false;
        };
        runInventorySwapDelayed(action);
    }

    private static int farthestHotbarSlot(int selected) {
        selected = Math.max(0, Math.min(8, selected));
        int distToZero = selected;
        int distToEight = 8 - selected;
        return distToEight >= distToZero ? 8 : 0;
    }

    private void tickFireworkPhase() {
        if (fwSkipPhaseTick) {
            fwSkipPhaseTick = false;
            return;
        }

        LocalPlayer player = Mc.player();
        if (player == null || Mc.mc().gameMode == null) {
            resetFireworkState();
            return;
        }

        if (fireworkPhase == FireworkPhase.WAIT_USE) {
            if (!player.isFallFlying()) {
                scheduleFireworkRestore();
                return;
            }
            Mc.mc().gameMode.useItem(player, InteractionHand.MAIN_HAND);
            fireworkPhase = FireworkPhase.WAIT_RESTORE;
            fwSkipPhaseTick = true;
            return;
        }

        if (fireworkPhase == FireworkPhase.WAIT_RESTORE) {
            scheduleFireworkRestore();
        }
    }

    private void scheduleFireworkRestore() {
        final int handler = fwInvHandler;
        final int hotbar = fwInvHotbar;
        final int prev = fwPrevHotbar;
        final boolean legit = fwLegit;

        fireworkPhase = FireworkPhase.IDLE;
        fwSkipPhaseTick = false;
        fwBusy = true;
        Runnable restore = () -> {
            LocalPlayer player = Mc.player();
            if (player != null && Mc.mc().gameMode != null) {
                if (handler >= 0) {
                    int sync = player.inventoryMenu.containerId;
                    int slot = Math.max(0, Math.min(8, hotbar));
                    Bridge.containerInput(sync, handler, slot, ContainerInput.SWAP, player);
                }
                if (prev >= 0) {
                    selectHotbar(prev, legit);
                }
            }
            resetFireworkState();
        };

        if (handler >= 0) {
            runInventorySwapDelayed(restore);
        } else {
            restore.run();
        }
    }

    private void resetFireworkState() {
        fireworkPhase = FireworkPhase.IDLE;
        fwPrevHotbar = -1;
        fwInvHandler = -1;
        fwInvHotbar = -1;
        fwLegit = true;
        fwSkipPhaseTick = false;
        fwBusy = false;
        preparedPlayer.clear();
        preparedWorld.clear();
    }

    private void selectHotbar(int slot, boolean legit) {
        LocalPlayer player = Mc.player();
        if (player == null)
            return;
        slot = Math.max(0, Math.min(8, slot));
        if (legit) {
            if (player.getInventory().getSelectedSlot() == slot)
                return;
            player.getInventory().setSelectedSlot(slot);
        } else {
            InvUtil.packetSelectSlot(slot);
        }
    }

    private void swapArmorWithInv(int invSlot) {
        Runnable action = () -> {
            LocalPlayer player = Mc.player();
            if (player == null || Mc.mc().gameMode == null)
                return;
            int sync = player.inventoryMenu.containerId;
            int from = toHandlerSlot(invSlot);
            int chestSlot = 6;

            Bridge.containerInput(sync, from, 0, ContainerInput.PICKUP, player);
            Bridge.containerInput(sync, chestSlot, 0, ContainerInput.PICKUP, player);
            if (!player.containerMenu.getCarried().isEmpty()) {
                Bridge.containerInput(sync, from, 0, ContainerInput.PICKUP, player);
            }
        };
        runMaybeDelayed(action);
    }

    private void runMaybeDelayed(Runnable action) {
        runInventorySwapDelayed(action);
    }

    private void runInventorySwapDelayed(Runnable action) {
        long d = Math.max(0L, (long) delay.getValue());
        long delayMs = Math.max(1L, d);
        long total = Math.max(delayMs + 15L, 20L);
        SwapManager.getInstance().schedule(total, delayMs, action, this);
    }

    private int findPreferredOrBestElytra() {
        int preferred = findMatchingInv(preferredElytra, true);
        if (preferred >= 0)
            return preferred;
        return findBestElytra();
    }

    private int findPreferredOrBestChest() {
        int preferred = findMatchingInv(preferredChest, false);
        if (preferred >= 0)
            return preferred;
        return findBestChestplate();
    }

    private int findMatchingInv(ItemStack remember, boolean elytra) {
        if (remember == null || remember.isEmpty())
            return -1;
        var inv = Mc.player().getInventory();
        for (int i = 0; i <= 35; i++) {
            ItemStack s = inv.getItem(i);
            if (elytra) {
                if (!s.is(Items.ELYTRA))
                    continue;
            } else {
                if (!isChestplate(s))
                    continue;
            }
            if (ItemStack.isSameItemSameComponents(s, remember))
                return i;
        }
        for (int i = 0; i <= 35; i++) {
            ItemStack s = inv.getItem(i);
            if (elytra) {
                if (s.is(Items.ELYTRA) && ItemStack.isSameItem(s, remember))
                    return i;
            } else if (isChestplate(s) && ItemStack.isSameItem(s, remember)) {
                return i;
            }
        }
        return -1;
    }

    private int findBestElytra() {
        var inv = Mc.player().getInventory();
        int best = -1;
        int bestScore = Integer.MIN_VALUE;
        for (int i = 0; i <= 35; i++) {
            ItemStack s = inv.getItem(i);
            if (!s.is(Items.ELYTRA))
                continue;
            int score = elytraScore(s);
            if (score > bestScore) {
                bestScore = score;
                best = i;
            }
        }
        return best;
    }

    private int findBestChestplate() {
        var inv = Mc.player().getInventory();
        int best = -1;
        int bestScore = Integer.MIN_VALUE;
        for (int i = 0; i <= 35; i++) {
            ItemStack s = inv.getItem(i);
            if (!isChestplate(s))
                continue;
            int score = chestScore(s);
            if (score > bestScore) {
                bestScore = score;
                best = i;
            }
        }
        return best;
    }

    private int findFireworkInvSlot() {
        var inv = Mc.player().getInventory();
        for (int i = 0; i <= 8; i++) {
            if (inv.getItem(i).is(Items.FIREWORK_ROCKET))
                return i;
        }
        for (int i = 9; i <= 35; i++) {
            if (inv.getItem(i).is(Items.FIREWORK_ROCKET))
                return i;
        }
        return -1;
    }

    private static int toHandlerSlot(int invSlot) {
        if (invSlot < 0)
            return invSlot;
        if (invSlot <= 8)
            return invSlot + 36;
        return invSlot;
    }

    private static boolean isChestplate(ItemStack stack) {
        if (stack == null || stack.isEmpty() || stack.is(Items.ELYTRA))
            return false;
        var equippable = stack.get(DataComponents.EQUIPPABLE);
        return equippable != null && equippable.slot() == EquipmentSlot.CHEST;
    }

    private static int elytraScore(ItemStack stack) {
        if (stack.isEmpty())
            return Integer.MIN_VALUE;
        int max = stack.getMaxDamage();
        int left = max <= 0 ? 1000 : (max - stack.getDamageValue());
        return left * 10;
    }

    private static int chestScore(ItemStack stack) {
        if (stack.isEmpty())
            return Integer.MIN_VALUE;
        int mat = 0;
        if (stack.is(Items.NETHERITE_CHESTPLATE))
            mat = 50;
        else if (stack.is(Items.DIAMOND_CHESTPLATE))
            mat = 40;
        else if (stack.is(Items.IRON_CHESTPLATE))
            mat = 30;
        else if (stack.is(Items.CHAINMAIL_CHESTPLATE))
            mat = 25;
        else if (stack.is(Items.GOLDEN_CHESTPLATE))
            mat = 20;
        else if (stack.is(Items.LEATHER_CHESTPLATE))
            mat = 10;
        else
            mat = 15;

        int max = stack.getMaxDamage();
        int left = max <= 0 ? 100 : (max - stack.getDamageValue());
        int ench = 0;
        var enchants = stack.getEnchantments();
        if (enchants != null && !enchants.isEmpty()) {
            ench = enchants.size() * 3;
        }
        return mat * 100 + left + ench;
    }

    @Override
    public void onDisable() {
        LocalPlayer player = Mc.player();
        if (player != null && player == preparedPlayer.get() && Mc.world() == preparedWorld.get()
            && Mc.mc().gameMode != null) {
            if (fwInvHandler >= 0)
                Bridge.containerInput(player.inventoryMenu.containerId, fwInvHandler, fwInvHotbar,
                    ContainerInput.SWAP, player);
            if (fwPrevHotbar >= 0)
                selectHotbar(fwPrevHotbar, fwLegit);
        }
        pressedLast.clear();
        preferredChest = ItemStack.EMPTY;
        preferredElytra = ItemStack.EMPTY;
        resetFireworkState();
    }
}
