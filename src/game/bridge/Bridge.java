package cc.leonware.internal;

import java.lang.invoke.MethodHandles;
import java.lang.invoke.VarHandle;
import java.lang.ref.WeakReference;
import java.util.ArrayList;
import java.util.Optional;
import net.minecraft.client.Minecraft;
import net.minecraft.client.multiplayer.ClientLevel;
import net.minecraft.client.player.ClientInput;
import net.minecraft.client.player.LocalPlayer;
import net.minecraft.client.renderer.entity.state.AvatarRenderState;
import net.minecraft.client.renderer.entity.state.EntityRenderState;
import net.minecraft.core.registries.BuiltInRegistries;
import net.minecraft.network.chat.Component;
import net.minecraft.network.chat.Style;
import net.minecraft.world.entity.Entity;
import net.minecraft.world.entity.EquipmentSlot;
import net.minecraft.world.entity.player.Player;
import net.minecraft.world.entity.vehicle.boat.Boat;
import net.minecraft.world.inventory.ContainerInput;
import net.minecraft.world.item.ItemStack;
import net.minecraft.world.item.component.UseEffects;
import net.minecraft.world.phys.AABB;
import net.minecraft.client.multiplayer.MultiPlayerGameMode;
import net.minecraft.world.InteractionHand;
import net.minecraft.world.InteractionResult;
import net.minecraft.world.entity.LivingEntity;
import net.minecraft.world.entity.projectile.ProjectileUtil;
import net.minecraft.world.item.AxeItem;
import net.minecraft.world.item.Items;
import net.minecraft.world.phys.BlockHitResult;
import net.minecraft.world.phys.EntityHitResult;
import net.minecraft.world.phys.HitResult;
import net.minecraft.world.phys.Vec3;

public final class Bridge {
    public static final int[] options = new int[128];
    public static final String[] customItems = {"", "", ""};
    public static volatile int actionBits;
    public static int actionPulses;
    public static volatile boolean menuOpen;
    public static volatile String friends = "";
    public static volatile String message = "";
    public static volatile int messageSequence;
    public static volatile int friendChanges;
    public static volatile int swapActions;
    public static volatile int pearlThrows;
    private static final GameModule[] modules = {new AutoTotemModule(),  new AutoSwapModule(),
                                                 new ClickPearlModule(), new ClickFriendModule(),
                                                 new ElytraSwapModule(), new ElytraRecastModule()};
    private static WeakReference<LocalPlayer> modulePlayer = new WeakReference<>(null);
    private static WeakReference<ClientLevel> moduleWorld = new WeakReference<>(null);
    private static final VarHandle rawBounds = findBounds();
    private static final ArrayList<CachedBox> expandedBounds = new ArrayList<>();
    private static final ThreadLocal<Integer> inventoryDepth = ThreadLocal.withInitial(() -> 0);
    private static final ArrayList<WeakReference<Object>> managedPackets = new ArrayList<>();

    private static void markManaged(Object packet) {
        synchronized (managedPackets) {
            managedPackets.removeIf(value -> value.get() == null);
            if (managedPackets.size() >= 512)
                managedPackets.remove(0);
            managedPackets.add(new WeakReference<>(packet));
        }
    }

    static boolean takeManaged(Object packet) {
        synchronized (managedPackets) {
            for (var iterator = managedPackets.iterator(); iterator.hasNext();) {
                Object value = iterator.next().get();
                if (value == null || value == packet) {
                    iterator.remove();
                    if (value == packet)
                        return true;
                }
            }
        }
        return false;
    }

    public static void sendGamePacket(Object listener,
                                      net.minecraft.network.protocol.Packet<?> packet) {
        if (inventoryDepth.get() > 0)
            markManaged(packet);
        ((net.minecraft.client.multiplayer.ClientPacketListener)listener).send(packet);
    }

    static void closeInventory(int id) {
        var packet = new net.minecraft.network.protocol.game.ServerboundContainerClosePacket(id);
        markManaged(packet);
        Mc.player().connection.send(packet);
    }
    private record CachedBox(WeakReference<Entity> owner, AABB original, AABB expanded,
                             double horizontal, double vertical) {}
    public static volatile boolean noSlow;
    public static volatile boolean boat;
    public static volatile boolean nameTags;
    public static volatile int boatMode;
    public static volatile float horizontal = 2.0f;
    public static volatile float vertical = 1.0f;
    public static volatile int noSlowTicks;
    public static volatile int noSlowOverrides;
    public static volatile int boatBoosts;
    private static WeakReference<LocalPlayer> lastPlayer = new WeakReference<>(null);
    private static boolean wasInVehicle;
    private static boolean boatActive;
    private static boolean cancelSlow;
    private static int cycle;

    private Bridge() {}
    public static long vulkanPresentAddress() {
        if (!Mc.mc().isSameThread())
            return Mc.mc().submit(Bridge::vulkanPresentAddress).join();
        try {
            var gpu = com.mojang.blaze3d.systems.RenderSystem.getDevice();
            var field = gpu.getClass().getDeclaredField("backend");
            field.setAccessible(true);
            return field.get(gpu) instanceof com.mojang.blaze3d.vulkan.VulkanDevice device
                ? device.vkDevice().getCapabilities().vkQueuePresentKHR
                : 0;
        } catch (ReflectiveOperationException error) {
            return 0;
        }
    }

    public static double[] sceneFrame() {
        return SceneAccess.frame();
    }
    public static void sceneAction(int operation, double[] values) {
        SceneAccess.action(operation, values);
    }
    public static double[] sceneContainers(double range, int mask) {
        return SceneAccess.containers(range, mask);
    }
    public static void sceneUse(int x, int y, int z, int face) {
        SceneAccess.use(x, y, z, face);
    }
    public static void sceneReset() {
        SceneAccess.reset();
    }
    public static void sceneResetLater() {
        Mc.mc().execute(SceneAccess::reset);
    }
    public static double[] healthData(Object value) {
        return SceneAccess.health(value);
    }
    public static Object[] droppedItems() {
        return SceneAccess.items();
    }
    public static String droppedName(Object value) {
        return SceneAccess.itemName(value);
    }

    public static synchronized float health(Object value, boolean absorption) {
        if (value == null)
            return 0;
        LivingEntity entity = (LivingEntity)value;
        return nativeEvents ? Float.intBitsToFloat(nativeFeature(value, null, absorption ? 14 : 15))
                            : entity.getHealth() + (absorption ? entity.getAbsorptionAmount() : 0);
    }

    public static void turnPlayer(Object value, double yaw, double pitch) {
        SceneAccess.turn(value, yaw, pitch);
    }

    public static void portalEffect(Object value, boolean fromPortal) {
        SceneAccess.portal(value, fromPortal);
    }

    public static void worldPerspective(Object value, float near, float far, float fov, float width,
                                        float height) {
        float aspect = Float.intBitsToFloat(dispatchFeature(null, null, 16));
        ((net.minecraft.client.renderer.Projection)value)
            .setupPerspective(near, far, fov, aspect > 0 ? height * aspect : width, height);
    }

    public static void handPerspective(Object value, float near, float far, float fov, float width,
                                       float height) {
        float aspect = Float.intBitsToFloat(dispatchFeature(null, null, 17));
        ((net.minecraft.client.renderer.Projection)value)
            .setupPerspective(near, far, fov, aspect > 0 ? height * aspect : width, height);
    }

    public static org.joml.Matrix4f cullingPerspective(Object value, float fov, float original,
                                                       float near, float far, boolean reverse) {
        float aspect = Float.intBitsToFloat(dispatchFeature(null, null, 16));
        return ((org.joml.Matrix4f)value)
            .perspective(fov, aspect > 0 ? aspect : original, near, far, reverse);
    }

    private static boolean nativeEvents;
    private static native void nativeTick(Object player, int phase);
    private static native int nativeFeature(Object value, Object extra, int kind);

    static synchronized int dispatchFeature(Object value, Object extra, int kind) {
        return nativeEvents ? nativeFeature(value, extra, kind) : 0;
    }

    public static synchronized void setNativeEvents(boolean enabled) {
        nativeEvents = enabled;
    }

    private static synchronized void dispatchNative(Object player, int phase) {
        if (nativeEvents)
            nativeTick(player, phase);
    }

    public static boolean movementSprinting(Object value) {
        dispatchNative(value, 1);
        LocalPlayer player = (LocalPlayer) value;
        if (player == null)
            return false;
        if (options[320] != 0 && player.isAlive() && !player.isSpectator()
            && !player.isSneaking() && player.isOnGround()) {
            var input = player.input;
            if (input != null && input.forwardKeyDown) {
                return true;
            }
        }
        return player.isSprinting();
    }

    private static VarHandle findBounds() {
        try {
            return MethodHandles.privateLookupIn(Entity.class, MethodHandles.lookup())
                .findVarHandle(Entity.class, "bb", AABB.class);
        } catch (ReflectiveOperationException error) {
            throw new ExceptionInInitializerError(error);
        }
    }

    public static AABB bounds(Object value) {
        Entity entity = (Entity)value;
        AABB box = (AABB)rawBounds.get(entity);
        if (!(entity.level() instanceof ClientLevel))
            return box;
        double horizontal = 0.0, vertical = 0.0;
        if (options[9] != 0 && entity instanceof Player && entity != Mc.player()) {
            horizontal = options[41] / 100.0;
            vertical = options[42] / 100.0;
        } else if (boat && entity instanceof Boat)
            horizontal = options[40] / 100.0;
        if (horizontal == 0.0 && vertical == 0.0)
            return box;
        synchronized (expandedBounds) {
            for (int index = expandedBounds.size() - 1; index >= 0; index--) {
                CachedBox cached = expandedBounds.get(index);
                Entity owner = cached.owner.get();
                if (owner == null) {
                    expandedBounds.remove(index);
                } else if (owner == entity) {
                    if (cached.original == box && cached.horizontal == horizontal &&
                        cached.vertical == vertical)
                        return cached.expanded;
                    expandedBounds.remove(index);
                    break;
                }
            }
            AABB expanded = box.inflate(horizontal, vertical, horizontal);
            if (expandedBounds.size() >= 512)
                expandedBounds.remove(0);
            expandedBounds.add(
                new CachedBox(new WeakReference<>(entity), box, expanded, horizontal, vertical));
            return expanded;
        }
    }

    public static void inputTick(Object value) {
        SwapManager.getInstance().beforeMotion();
        ((ClientInput)value).tick();
        LocalPlayer player = Minecraft.getInstance().player;
        if (player != null && player.input == value)
            dispatchNative(player, 0);
    }

    public static void poll() {
        PacketBridge.install();
        LocalPlayer player = Mc.player();
        if (player != modulePlayer.get() || Mc.world() != moduleWorld.get()) {
            dispatchFeature(null, null, 9);
            for (GameModule module : modules)
                module.stop();
            SwapManager.getInstance().cancelAll();
            modulePlayer = new WeakReference<>(player);
            moduleWorld = new WeakReference<>(Mc.world());
            lastPlayer.clear();
            boatActive = false;
            cycle = 0;
            cancelSlow = false;
        }
        FriendManager.getInstance().synchronize();
        for (GameModule module : modules)
            module.refresh();
    }
    public static void configLoaded() {
        dispatchFeature(null, null, 8);
        for (GameModule module : modules)
            module.stop();
        SwapManager.getInstance().cancelAll();
        actionPulses = 0;
    }

    public static void notice(String text) {
        message = text;
        messageSequence++;
    }

    public static boolean swapsSlowed() {
        return SwapManager.getInstance().isSlowed();
    }

    static void containerInput(int container, int slot, int button, ContainerInput input,
                               Player player) {
        if (Mc.mc().gameMode == null)
            return;
        inventoryDepth.set(inventoryDepth.get() + 1);
        try {
            Mc.mc().gameMode.handleContainerInput(container, slot, button, input, player);
        } finally {
            inventoryDepth.set(inventoryDepth.get() - 1);
        }
        swapActions++;
    }

    public static String[] catalog() {
        ArrayList<String> items = new ArrayList<>();
        for (var item : BuiltInRegistries.ITEM) {
            String id = BuiltInRegistries.ITEM.getKey(item).toString();
            String name = id;
            try {
                name = item.getName(new ItemStack(item)).getString();
            } catch (IllegalStateException | NullPointerException ignored) {
            }
            items.add(id + "\t" + name);
        }
        items.sort(String::compareToIgnoreCase);
        return items.toArray(String[] ::new);
    }

    private static void beforeTick(Entity entity) {
        LocalPlayer player = Minecraft.getInstance().player;
        if (entity != player || player == null)
            return;
        poll();
        SwapManager.getInstance().tick();
        dispatchNative(player, 3);
        for (GameModule module : modules)
            if (module.isEnabled())
                module.tick();
        actionPulses = 0;
        SwapManager.getInstance().beforeMotion();
        if (player != lastPlayer.get()) {
            lastPlayer = new WeakReference<>(player);
            boatActive = false;
            cycle = 0;
        }
        cancelSlow = false;
        if (noSlow && player.isUsingItem()) {
            noSlowTicks++;
            if (++cycle >= 2) {
                cycle = 0;
                cancelSlow = true;
            }
        } else
            cycle = 0;
        if (boat && !boatActive)
            wasInVehicle = player.isPassenger();
        boatActive = boat;
    }

    private static void afterTick(Entity entity) {
        if (!(entity instanceof LocalPlayer player) || player != lastPlayer.get() || !boat)
            return;
        boolean boost = false;
        if (boatMode == 0) {
            boost = wasInVehicle && !player.isPassenger();
            wasInVehicle = player.isPassenger();
        } else {
            AABB area = player.getBoundingBox().inflate(0.899);
            for (Entity other : Minecraft.getInstance().level.entitiesForRendering()) {
                if (other instanceof Boat && area.intersects(other.getBoundingBox())) {
                    boost = true;
                    break;
                }
            }
        }
        if (!boost)
            return;
        double yaw = Math.toRadians(player.getYRot());
        double x = -Math.sin(yaw) * horizontal;
        double z = Math.cos(yaw) * horizontal;
        if (boatMode == 0)
            player.setDeltaMovement(x, vertical, z);
        else
            player.push(x, vertical, z);
        boatBoosts++;
    }

    public static void tick(Object value) {
        Entity entity = (Entity)value;
        beforeTick(entity);
        entity.tick();
        if (entity == Mc.player())
            dispatchNative(entity, 2);
        afterTick(entity);
    }

    public static void rideTick(Object value) {
        Entity entity = (Entity)value;
        beforeTick(entity);
        entity.rideTick();
        if (entity == Mc.player())
            dispatchNative(entity, 2);
        afterTick(entity);
    }

    public static float multiplier(Object value) {
        float vanilla = ((UseEffects)value).speedMultiplier();
        if (noSlow && cancelSlow) {
            noSlowOverrides++;
            return 1.0f;
        }
        return vanilla;
    }

    public static void setName(Object value, Object text) {
        EntityRenderState state = (EntityRenderState)value;
        state.nameTag = nameTags && state instanceof AvatarRenderState ? null : (Component)text;
    }

    public static void setScore(Object value, Object text) {
        EntityRenderState state = (EntityRenderState)value;
        state.scoreText = nameTags && state instanceof AvatarRenderState ? null : (Component)text;
    }

    public static String[] describe(Object value) {
        Player player = (Player)value;
        ArrayList<String> result = new ArrayList<>();
        Component prefix =
            player.getTeam() == null ? Component.empty() : player.getTeam().getPlayerPrefix();
        int[] color = {-1};
        StringBuilder styledPrefix = new StringBuilder();
        prefix.visit((style, text) -> {
            if (color[0] == -1 && !text.isBlank() && style.getColor() != null)
                color[0] = style.getColor().getValue();
            styledPrefix
                .append(style.getColor() == null
                            ? "\u00a7r"
                            : String.format("\u00a7#%06x", style.getColor().getValue()))
                .append(text);
            return Optional.empty();
        }, Style.EMPTY);
        result.add(styledPrefix.toString());
        result.add(Integer.toString(color[0]));
        result.add(player.getScoreboardName());
        result.add(Float.toString(Math.round(health(player, true) * 10.0f) / 10.0f));
        EquipmentSlot[] slots = {EquipmentSlot.MAINHAND, EquipmentSlot.HEAD, EquipmentSlot.CHEST,
                                 EquipmentSlot.LEGS,     EquipmentSlot.FEET, EquipmentSlot.OFFHAND};
        for (EquipmentSlot slot : slots) {
            ItemStack stack = player.getItemBySlot(slot);
            if (stack.isEmpty())
                continue;
            result.add(BuiltInRegistries.ITEM.getKey(stack.getItem()).toString());
            result.add(Integer.toString(stack.isStackable() ? stack.getCount() : 1));
            StringBuilder enchantments = new StringBuilder();
            var enchants = stack.getEnchantments();
            for (var holder : enchants.keySet()) {
                if (!enchantments.isEmpty())
                    enchantments.append('\n');
                String id =
                    holder.unwrapKey().map(key -> key.identifier().getPath()).orElse("ench");
                enchantments.append(id).append(':').append(enchants.getLevel(holder));
            }
            result.add(enchantments.toString());
        }
        return result.toArray(String[] ::new);
    }

    public static HitResult raycastHitResult(Object value, float partial, Object cameraValue) {
        LocalPlayer player = (LocalPlayer)value;
        Entity camera = (Entity)cameraValue;
        HitResult vanilla = player.raycastHitResult(partial, camera);
        if (!(vanilla instanceof EntityHitResult hit) ||
            dispatchFeature(hit.getEntity(), null, 2) == 0)
            return vanilla;
        double reach = Math.max(player.blockInteractionRange(), player.entityInteractionRange());
        Vec3 from = camera.getEyePosition(partial);
        Vec3 direction = camera.getViewVector(partial);
        HitResult block = camera.pick(player.blockInteractionRange(), partial, false);
        double distance = Math.min(reach * reach, from.distanceToSqr(block.getLocation()));
        EntityHitResult entity = ProjectileUtil.getEntityHitResult(
            camera, from, from.add(direction.scale(reach)),
            camera.getBoundingBox().expandTowards(direction.scale(reach)).inflate(1.0),
            candidate
            -> !candidate.isSpectator() && candidate.isPickable() &&
                   dispatchFeature(candidate, null, 2) == 0,
            distance);
        if (entity != null && from.distanceToSqr(entity.getLocation()) <=
                                  player.entityInteractionRange() * player.entityInteractionRange())
            return entity;
        return block;
    }

    public static InteractionResult useItemOn(Object mode, Object playerValue, InteractionHand hand,
                                              BlockHitResult hit) {
        LocalPlayer player = (LocalPlayer)playerValue;
        if (SceneAccess.active() || dispatchFeature(null, null, 19) != 0)
            return InteractionResult.SUCCESS;
        var state = player.level().getBlockState(hit.getBlockPos());
        var block = state.getBlock();
        if (dispatchFeature(BuiltInRegistries.BLOCK.getKey(block).toString(),
                            block.getClass().getSimpleName(), 3) != 0)
            return InteractionResult.PASS;
        return ((MultiPlayerGameMode)mode).useItemOn(player, hand, hit);
    }

    public static InteractionResult interact(Object mode, Object playerValue, Object entityValue,
                                             EntityHitResult hit, InteractionHand hand) {
        Entity entity = (Entity)entityValue;
        if (SceneAccess.active())
            return InteractionResult.PASS;
        if (dispatchFeature(entity, null, 4) != 0)
            return InteractionResult.PASS;
        return ((MultiPlayerGameMode)mode).interact((Player)playerValue, entity, hit, hand);
    }

    public static void attack(Object mode, Object player, Object target) {
        performAttack(mode, player, target);
    }

    public static boolean performAttack(Object mode, Object player, Object target) {
        if (SceneAccess.active() || dispatchFeature(target, player, 5) != 0)
            return false;
        ((MultiPlayerGameMode)mode).attack((Player)player, (Entity)target);
        return true;
    }

    public static double[] entityData(Object value) {
        Entity entity = (Entity)value;
        AABB box = (AABB)rawBounds.get(entity);
        return new double[] {entity.getId(), entity.isAlive() && !entity.isRemoved() ? 1 : 0,
                             entity.getX(),  entity.getY(),
                             entity.getZ(),  box.minX,
                             box.minY,       box.minZ,
                             box.maxX,       box.maxY,
                             box.maxZ};
    }

    public static String entityName(Object value) {
        return ((Entity)value).getName().getString();
    }

    public static String entityType(Object value) {
        return ((Entity)value).getType().getDescriptionId();
    }

    public static double[] featureFrame(Object value, double reach) {
        LocalPlayer player = (LocalPlayer)value;
        int axe = -1;
        for (int slot = 0; slot < 9; slot++)
            if (player.getInventory().getItem(slot).getItem() instanceof AxeItem) {
                axe = slot;
                break;
            }
        Entity target = Mc.mc().hitResult instanceof EntityHitResult hit ? hit.getEntity() : null;
        boolean shield =
            target instanceof Player other && other.isAlive() && other.isUsingItem() &&
            other.getUseItem().is(Items.SHIELD) && player.distanceToSqr(other) <= reach * reach &&
            other.getViewVector(1.0f)
                    .multiply(1.0, 0.0, 1.0)
                    .dot(player.position().subtract(other.position()).multiply(1.0, 0.0, 1.0)) > 0;
        AABB box = (AABB)rawBounds.get(player);
        boolean available = !SceneAccess.active() && Mc.mc().gui.screen() == null &&
                            player.isAlive() && !player.isSpectator() && !player.isUsingItem() &&
                            player.containerMenu == player.inventoryMenu;
        return new double[] {player.tickCount,
                             player.getId(),
                             player.getInventory().getSelectedSlot(),
                             available ? 1 : 0,
                             player.getAttackStrengthScale(0.5f),
                             axe,
                             shield && dispatchFeature(target, null, 10) == 0 ? target.getId() : -1,
                             player.getX(),
                             player.getY(),
                             player.getZ(),
                             box.minX,
                             box.minY,
                             box.minZ,
                             box.maxX,
                             box.maxY,
                             box.maxZ};
    }

    public static String heldItem() {
        var player = Mc.player();
        return player == null || player.getMainHandItem().isEmpty()
            ? ""
            : BuiltInRegistries.ITEM.getKey(player.getMainHandItem().getItem()).toString();
    }

    public static int findBoundItem(String id) {
        var player = Mc.player();
        if (player == null)
            return -1;
        for (int slot = 0; slot < 36; slot++) {
            ItemStack stack = player.getInventory().getItem(slot);
            if (!stack.isEmpty() &&
                BuiltInRegistries.ITEM.getKey(stack.getItem()).toString().equals(id))
                return slot;
        }
        return -1;
    }

    public static boolean featureAction(int operation, int slot, boolean legit) {
        if (!Mc.mc().isSameThread())
            return Mc.mc().submit(() -> featureAction(operation, slot, legit)).join();
        var player = Mc.player();
        if (player == null || Mc.mc().gameMode == null)
            return false;
        switch (operation) {
        case 1:
            if (legit)
                player.getInventory().setSelectedSlot(slot);
            else
                InvUtil.packetSelectSlot(slot);
            break;
        case 2:
            containerInput(player.inventoryMenu.containerId, InvUtil.toHandlerSlot(slot % 64),
                           slot / 64, ContainerInput.SWAP, player);
            break;
        case 3:
            Mc.mc().gameMode.useItem(player, InteractionHand.MAIN_HAND);
            break;
        case 4:
            SwapManager.getInstance().reserveNative(true, true);
            break;
        case 5:
            SwapManager.getInstance().reserveNative(false, false);
            break;
        case 6:
            if (!(Mc.mc().hitResult instanceof EntityHitResult hit) ||
                !performAttack(Mc.mc().gameMode, player, hit.getEntity()))
                return false;
            player.swing(InteractionHand.MAIN_HAND);
            break;
        case 7:
            SwapManager.getInstance().reserveNative(true, false);
            break;
        default:
            return false;
        }
        return true;
    }

    public static boolean livingEntity(Object value) {
        return value instanceof LivingEntity && value != Mc.player();
    }

    public static int selectedSlot() {
        return Mc.player() == null ? -1 : Mc.player().getInventory().getSelectedSlot();
    }

    public static boolean boundItemAt(int slot, String id) {
        var player = Mc.player();
        if (player == null)
            return false;
        ItemStack stack = player.getInventory().getItem(slot);
        return !stack.isEmpty() &&
            BuiltInRegistries.ITEM.getKey(stack.getItem()).toString().equals(id);
    }

    public static Object swapSnapshot(int source, int destination) {
        var inventory = Mc.player().getInventory();
        return new ItemStack[] {inventory.getItem(source).copy(),
                                inventory.getItem(destination).copy()};
    }

    public static boolean restoreSwap(int source, int destination, Object value) {
        if (!Mc.mc().isSameThread())
            return Mc.mc().submit(() -> restoreSwap(source, destination, value)).join();
        if (!(value instanceof ItemStack[] snapshot) || Mc.player() == null)
            return false;
        var inventory = Mc.player().getInventory();
        ItemStack current = inventory.getItem(destination);
        if (!ItemStack.matches(inventory.getItem(source), snapshot[1]) ||
            (!current.isEmpty() && (!ItemStack.isSameItemSameComponents(current, snapshot[0]) ||
                                    current.getCount() > snapshot[0].getCount())))
            return false;
        return featureAction(2, source + destination * 64, true);
    }

    public static void replayPacket(Object value, boolean deliver) {
        PacketBridge.replay(value, deliver);
    }

    public static double[] packetData(Object value) {
        PacketBridge.Event event = (PacketBridge.Event)value;
        return new double[] {event.kind(), event.id(), event.x(), event.y(), event.z()};
    }

    public static boolean sameWorld(Object player, Object world) {
        return player == Mc.player() && world == Mc.world();
    }

    public static Object currentWorld() {
        return Mc.world();
    }

    public static void reset() {
        setNativeEvents(false);
        PacketBridge.remove();
        for (GameModule module : modules)
            module.stop();
        SwapManager.getInstance().cancelAll();
        modulePlayer.clear();
        moduleWorld.clear();
        java.util.Arrays.fill(options, 0);
        java.util.Arrays.fill(customItems, "");
        FriendManager.getInstance().clear();
        friends = "";
        message = "";
        menuOpen = false;
        synchronized (expandedBounds) {
            expandedBounds.clear();
        }
        actionBits = 0;
        actionPulses = 0;
        noSlow = false;
        boat = false;
        nameTags = false;
        cancelSlow = false;
        cycle = 0;
        boatActive = false;
        lastPlayer.clear();
    }
}
