package cc.leonware.internal;

import com.mojang.blaze3d.platform.InputConstants;
import java.lang.ref.WeakReference;
import java.util.ArrayList;
import java.util.List;
import net.minecraft.client.KeyMapping;
import net.minecraft.client.multiplayer.ClientLevel;
import net.minecraft.client.player.LocalPlayer;
import org.lwjgl.glfw.GLFW;

final class SwapManager {
    private static final SwapManager INSTANCE = new SwapManager();
    private final List<Entry> entries = new ArrayList<>();
    private boolean slowed;
    private int nativeReservations;
    private int nativeSlowReservations;

    void reserveNative(boolean reserve, boolean slow) {
        reserveOwner(1, reserve, slow);
    }

    void reserveOwner(int owner, boolean reserve, boolean slow) {
        nativeReservations = reserve ? nativeReservations | owner : nativeReservations & ~owner;
        nativeSlowReservations =
            reserve && slow ? nativeSlowReservations | owner : nativeSlowReservations & ~owner;
        if (nativeSlowReservations != 0) {
            releaseKeys();
            slowed = true;
        } else if (entries.isEmpty() && slowed) {
            resetKeys();
        }
    }

    static SwapManager getInstance() {
        return INSTANCE;
    }
    boolean isSlowed() {
        return slowed || nativeReservations != 0;
    }

    void schedule(long totalMs, long delayMs, Runnable action, GameModule owner) {
        long now = System.nanoTime();
        entries.add(new Entry(now + delayMs * 1_000_000L, now + totalMs * 1_000_000L, action, owner,
                              owner.generation, Mc.player(), Mc.world()));
        if (!slowed) {
            releaseKeys();
            slowed = true;
        }
    }

    void cancel(GameModule owner) {
        entries.removeIf(entry -> entry.owner == owner);
        if (entries.isEmpty() && nativeSlowReservations == 0 && slowed)
            resetKeys();
    }

    void cancelAll() {
        entries.clear();
        nativeReservations = 0;
        nativeSlowReservations = 0;
        if (slowed)
            resetKeys();
    }

    void beforeMotion() {
        if (slowed)
            releaseKeys();
    }

    void tick() {
        if (!slowed && entries.isEmpty())
            return;
        long now = System.nanoTime();
        for (Entry entry : List.copyOf(entries)) {
            if (!entry.owner.isEnabled() || entry.generation != entry.owner.generation ||
                entry.player.get() != Mc.player() || entry.world.get() != Mc.world()) {
                entries.remove(entry);
                continue;
            }
            if (!entry.executed && now >= entry.executeAt) {
                entry.executed = true;
                entry.action.run();
            }
        }
        entries.removeIf(entry -> entry.executed && now >= entry.endAt);
        if (entries.isEmpty() && nativeSlowReservations == 0 && slowed)
            resetKeys();
    }

    private KeyMapping[] movementKeys() {
        var options = Mc.options();
        return new KeyMapping[] {options.keyUp,    options.keyDown, options.keyLeft,
                                 options.keyRight, options.keyJump, options.keySprint};
    }

    private void releaseKeys() {
        for (KeyMapping key : movementKeys())
            key.setDown(false);
        if (Mc.player() != null && Mc.player().isSprinting())
            Mc.player().setSprinting(false);
    }

    private void resetKeys() {
        slowed = false;
        var window = Mc.mc().getWindow();
        if (window == null)
            return;
        for (KeyMapping key : movementKeys()) {
            var input = InputConstants.getKey(key.saveString());
            boolean down = !Bridge.menuOpen && switch (input.getType()) {
                case KEYSYM -> InputConstants.isKeyDown(window, input.getValue());
                case MOUSE ->
                    GLFW.glfwGetMouseButton(window.handle(), input.getValue()) == GLFW.GLFW_PRESS;
                default -> false;
            };
            key.setDown(down);
        }
    }

    private static final class Entry {
        final long executeAt, endAt;
        final Runnable action;
        final GameModule owner;
        final int generation;
        final WeakReference<LocalPlayer> player;
        final WeakReference<ClientLevel> world;
        boolean executed;

        Entry(long executeAt, long endAt, Runnable action, GameModule owner, int generation,
              LocalPlayer player, ClientLevel world) {
            this.executeAt = executeAt;
            this.endAt = endAt;
            this.action = action;
            this.owner = owner;
            this.generation = generation;
            this.player = new WeakReference<>(player);
            this.world = new WeakReference<>(world);
        }
    }
}
