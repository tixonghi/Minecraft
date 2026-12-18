package cc.leonware.internal;

import net.minecraft.client.player.LocalPlayer;
import net.minecraft.world.InteractionHand;
import net.minecraft.world.inventory.ContainerInput;
import net.minecraft.world.item.Items;
import org.lwjgl.glfw.GLFW;

public final class ClickPearlModule extends GameModule {
    private final Options.Key throwBind = new Options.Key(81);
    private final Options.Number delay = new Options.Number(82);
    private final Options.Flag legit = new Options.Flag(83);

    private boolean pressedLast;
    private boolean busy;

    private enum Phase { IDLE, WAIT_USE, WAIT_RESTORE }

    private Phase phase = Phase.IDLE;
    private int prevHotbar = -1;
    private int invHandler = -1;
    private int invHotbar = -1;
    private boolean useLegit = true;
    private boolean skipPhaseTick;
    private java.lang.ref.WeakReference<LocalPlayer> preparedPlayer =
        new java.lang.ref.WeakReference<>(null);
    private java.lang.ref
        .WeakReference<net.minecraft.client.multiplayer.ClientLevel> preparedWorld =
        new java.lang.ref.WeakReference<>(null);

    public ClickPearlModule() {
        super(14);
    }

    @Override
    public void onDisable() {
        pressedLast = false;
        restorePrepared();
        resetState();
    }

    private void restorePrepared() {
        LocalPlayer player = Mc.player();
        if (player == null || player != preparedPlayer.get() || Mc.world() != preparedWorld.get()
            || Mc.mc().gameMode == null)
            return;
        if (invHandler >= 0)
            Bridge.containerInput(player.inventoryMenu.containerId, invHandler, invHotbar,
                ContainerInput.SWAP, player);
        if (prevHotbar >= 0)
            selectHotbar(prevHotbar, useLegit);
    }
    public void tick() {
        if (Mc.player() == null || Mc.world() == null) {
            pressedLast = false;
            return;
        }

        if (phase != Phase.IDLE) {
            tickPhase();
        }

        if (Bridge.menuOpen || Mc.mc().gui.screen() != null) {
            pressedLast = false;
            return;
        }
        if (phase != Phase.IDLE || busy)
            return;
        if (!throwBind.isBound())
            return;

        boolean down = isPressed(throwBind.getKey());
        if (Options.justPressed(throwBind.getKey(), pressedLast)) {
            startThrow();
        }
        pressedLast = down;
    }

    private void startThrow() {
        LocalPlayer player = Mc.player();
        if (player == null || Mc.mc().gameMode == null)
            return;

        int pearlSlot = findPearlSlot();
        if (pearlSlot < 0)
            return;

        int prev = player.getInventory().getSelectedSlot();
        boolean legitMode = legit.getValue();
        boolean fromInventory = pearlSlot > 8;

        busy = true;
        Runnable prepare = () -> {
            LocalPlayer p = Mc.player();
            if (p == null || Mc.mc().gameMode == null) {
                resetState();
                return;
            }

            prevHotbar = prev;
            preparedPlayer = new java.lang.ref.WeakReference<>(p);
            preparedWorld = new java.lang.ref.WeakReference<>(Mc.world());
            useLegit = legitMode;

            if (!fromInventory) {
                invHandler = -1;
                invHotbar = -1;
                selectHotbar(pearlSlot, legitMode);
            } else {
                int sync = p.inventoryMenu.containerId;
                int handler = InvUtil.toHandlerSlot(pearlSlot);
                int targetHotbar = InvUtil.farthestHotbarSlot(prev);
                Bridge.containerInput(sync, handler, targetHotbar, ContainerInput.SWAP, p);
                invHandler = handler;
                invHotbar = targetHotbar;
                selectHotbar(targetHotbar, legitMode);
            }

            phase = Phase.WAIT_USE;
            skipPhaseTick = true;
            busy = false;
        };

        if (fromInventory) {
            scheduleWithSwapManager(prepare);
        } else {
            long d = configuredDelayMs();
            if (d > 0L) {
                scheduleWithSwapManager(prepare);
            } else {
                prepare.run();
            }
        }
    }

    private void tickPhase() {
        if (skipPhaseTick) {
            skipPhaseTick = false;
            return;
        }

        LocalPlayer player = Mc.player();
        if (player == null || Mc.mc().gameMode == null) {
            resetState();
            return;
        }

        if (phase == Phase.WAIT_USE) {
            Mc.mc().gameMode.useItem(player, InteractionHand.MAIN_HAND);
            Bridge.pearlThrows++;
            phase = Phase.WAIT_RESTORE;
            skipPhaseTick = true;
            return;
        }

        if (phase == Phase.WAIT_RESTORE) {
            scheduleRestore();
        }
    }

    private void scheduleRestore() {
        final int handler = invHandler;
        final int hotbar = invHotbar;
        final int prev = prevHotbar;
        final boolean legitMode = useLegit;

        phase = Phase.IDLE;
        skipPhaseTick = false;
        busy = true;

        Runnable restore = () -> {
            LocalPlayer player = Mc.player();
            if (player != null && Mc.mc().gameMode != null) {
                if (handler >= 0) {
                    int sync = player.inventoryMenu.containerId;
                    int slot = Math.max(0, Math.min(8, hotbar));
                    Bridge.containerInput(sync, handler, slot, ContainerInput.SWAP, player);
                }
                if (prev >= 0) {
                    selectHotbar(prev, legitMode);
                }
            }
            resetState();
        };

        if (handler >= 0) {
            scheduleWithSwapManager(restore);
        } else {
            restore.run();
        }
    }

    private void scheduleWithSwapManager(Runnable action) {
        long delayMs = Math.max(1L, configuredDelayMs());
        SwapManager.getInstance().schedule(delayMs + 35L, delayMs, action, this);
    }

    private long configuredDelayMs() {
        return Math.max(0L, (long) delay.getValue());
    }

    private void resetState() {
        phase = Phase.IDLE;
        prevHotbar = -1;
        invHandler = -1;
        invHotbar = -1;
        useLegit = true;
        skipPhaseTick = false;
        busy = false;
        preparedPlayer.clear();
        preparedWorld.clear();
    }

    private void selectHotbar(int slot, boolean legitMode) {
        LocalPlayer player = Mc.player();
        if (player == null)
            return;
        slot = Math.max(0, Math.min(8, slot));
        if (legitMode) {
            if (player.getInventory().getSelectedSlot() == slot)
                return;
            player.getInventory().setSelectedSlot(slot);
        } else {
            InvUtil.packetSelectSlot(slot);
        }
    }

    private int findPearlSlot() {
        int hotbar = InvUtil.findItemHotbar(Items.ENDER_PEARL);
        if (hotbar >= 0)
            return hotbar;
        return InvUtil.findItemInventory(Items.ENDER_PEARL);
    }

    private static boolean isPressed(int bind) {
        return !Bridge.menuOpen && Options.pressed(bind);
    }
}
