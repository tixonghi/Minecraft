package cc.leonware.internal;

abstract class GameModule {
    private final int id;
    private boolean active;
    int generation;

    GameModule(int id) {
        this.id = id;
    }

    final void refresh() {
        boolean requested = Bridge.options[id] != 0;
        if (requested == active)
            return;
        active = requested;
        generation++;
        if (active)
            onEnable();
        else {
            SwapManager.getInstance().cancel(this);
            onDisable();
        }
    }

    final void stop() {
        if (!active)
            return;
        active = false;
        generation++;
        SwapManager.getInstance().cancel(this);
        onDisable();
    }

    final boolean isEnabled() {
        return active;
    }
    public void onEnable() {}
    public void onDisable() {}
    abstract void tick();
}
