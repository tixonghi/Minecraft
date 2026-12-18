package cc.leonware.internal;

import com.mojang.blaze3d.platform.InputConstants;
import net.minecraft.client.gui.screens.inventory.InventoryScreen;
import net.minecraft.core.registries.BuiltInRegistries;
import net.minecraft.resources.Identifier;
import net.minecraft.world.inventory.ContainerInput;
import net.minecraft.network.protocol.game.ServerboundContainerClosePacket;
import net.minecraft.world.item.ItemStack;
import net.minecraft.world.item.Items;
import org.lwjgl.glfw.GLFW;

public class AutoSwapModule extends GameModule {
    private static final String TOTEM = "Тотем";
    private static final String TALISMAN = "Талисман";
    private static final String SHIELD = "Щит";
    private static final String BALL = "Шар";
    private static final String GAPPLE = "Гепл";
    private static final String ENCHANTED_GAPPLE = "Чарка";
    private static final String STICK = "Палка";
    private static final String CUSTOM = "Свой предмет";

    private static final String[] ITEM_OPTIONS =
        new String[] {TOTEM, TALISMAN, SHIELD, BALL, GAPPLE, ENCHANTED_GAPPLE, STICK, CUSTOM};

    private final Options.Choice firstItem = new Options.Choice(50, ITEM_OPTIONS);
    private final Options.Choice secondItem = new Options.Choice(51, ITEM_OPTIONS);
    private final Options.Choice thirdItem = new Options.Choice(53, ITEM_OPTIONS);
    private final Options.Text customItem1 = new Options.Text(0);
    private final Options.Text customItem2 = new Options.Text(1);
    private final Options.Text customItem3 = new Options.Text(2);
    private final Options.Flag thirdItemEnabled = new Options.Flag(52);
    private final Options.Key firstBind = new Options.Key(57);
    private final Options.Key secondBind = new Options.Key(58);
    private final Options.Flag bypass = new Options.Flag(54);
    private final Options.Number swapDelay = new Options.Number(55);

    private boolean wasFirstBindPressed = false;
    private boolean wasSecondBindPressed = false;
    private int activeItemState = 0;
    private int slot1 = -1;
    private int slot2 = -1;
    private int slot3 = -1;
    private String sig1 = null;
    private String sig2 = null;
    private String sig3 = null;
    private final int[] selectedTypes = {-1, -1, -1, -1};
    private final String[] selectedItems = {"", "", ""};

    public AutoSwapModule() {
        super(7);
    }

    @Override
    public void onEnable() {
        wasFirstBindPressed = false;
        wasSecondBindPressed = false;
        activeItemState = 0;
    }

    @Override
    public void onDisable() {
        wasFirstBindPressed = false;
        wasSecondBindPressed = false;
        activeItemState = 0;
        slot1 = -1;
        slot2 = -1;
        slot3 = -1;
        sig1 = null;
        sig2 = null;
        sig3 = null;
    }
    public void tick() {
        refreshSelection();
        if (Mc.player() == null || Mc.world() == null || Mc.mc().gameMode == null)
            return;

        var screen = Mc.mc().gui.screen();
        if (screen != null && !(screen instanceof InventoryScreen))
            return;

        boolean firstDown = isBindDown(firstBind);
        boolean secondDown = thirdItemEnabled.getValue() && isBindDown(secondBind);

        if (Options.justPressed(firstBind.getKey(), wasFirstBindPressed)) {
            onFirstBind();
        } else if (thirdItemEnabled.getValue() &&
                   Options.justPressed(secondBind.getKey(), wasSecondBindPressed)) {
            onSecondBind();
        }

        wasFirstBindPressed = firstDown;
        wasSecondBindPressed = secondDown;
    }
    private void refreshSelection() {
        int[] ids = {50, 51, 53, 52};
        boolean changed = false;
        for (int index = 0; index < ids.length; index++) {
            int current = Bridge.options[ids[index]];
            changed |= selectedTypes[index] != current;
            selectedTypes[index] = current;
        }
        for (int index = 0; index < selectedItems.length; index++) {
            changed |= !selectedItems[index].equals(Bridge.customItems[index]);
            selectedItems[index] = Bridge.customItems[index];
        }
        if (changed) {
            SwapManager.getInstance().cancel(this);
            onDisable();
            onEnable();
        }
    }

    private boolean isBindDown(Options.Key bind) {
        return !Bridge.menuOpen && bind.isBound() && Options.pressed(bind.getKey());
    }

    private void onFirstBind() {
        if (SwapManager.getInstance().isSlowed())
            return;

        int current = getActiveItem();
        int target;
        if (current == 1) {
            target = 2;
        } else if (current == 2) {
            target = 1;
        } else if (current == 3) {
            target = 1;
        } else {
            target = 1;
        }

        doSwapTo(target, current);
    }

    private void onSecondBind() {
        if (!thirdItemEnabled.getValue())
            return;
        if (SwapManager.getInstance().isSlowed())
            return;

        int current = getActiveItem();
        int target;
        if (current == 2) {
            target = 3;
        } else if (current == 3) {
            target = 2;
        } else if (current == 1) {
            target = 3;
        } else {
            target = 3;
        }

        doSwapTo(target, current);
    }

    private void doSwapTo(int target, int current) {
        int slot = findSlotForTarget(target);
        String targetTypeName = getTargetTypeName(target);

        if (slot == -1) {
            Bridge.notice("Предмет не найден: " + targetTypeName);
            return;
        }

        ItemStack offhand = Mc.player().getOffhandItem();
        ItemStack targetStack = Mc.player().getInventory().getItem(slot);

        String display =
            !targetStack.isEmpty() ? targetStack.getHoverName().getString() : targetTypeName;
        Bridge.notice("Выбран: " + display);

        if (current >= 1 && current <= 3 && !offhand.isEmpty()) {
            setTargetSig(current, getSignature(offhand));
            setTargetSlot(current, slot);
        }

        setTargetSig(target, getSignature(targetStack));
        setTargetSlot(target, -1);
        activeItemState = target;

        executeSwap(slot);
    }

    private void executeSwap(int invSlot) {
        var player = Mc.player();
        var world = Mc.world();
        if (Mc.mc().gameMode == null || player == null)
            return;
        int handlerSlot = invToHandler(invSlot);
        int version = generation;
        ItemStack expected = player.getInventory().getItem(invSlot).copy();
        ItemStack offhand = player.getOffhandItem().copy();
        Runnable action = () -> {
            if (generation != version || !isEnabled() || Mc.player() != player ||
                Mc.world() != world || Mc.mc().gameMode == null ||
                player.containerMenu != player.inventoryMenu ||
                !ItemStack.matches(expected, player.getInventory().getItem(invSlot)) ||
                !ItemStack.matches(offhand, player.getOffhandItem()))
                return;
            Bridge.containerInput(player.inventoryMenu.containerId, handlerSlot, 40,
                                  ContainerInput.SWAP, player);
            Bridge.closeInventory(player.inventoryMenu.containerId);
        };
        if (bypass.getValue()) {
            long delayMs = Math.max(1L, swapDelay.getInt());
            SwapManager.getInstance().schedule(Math.max(delayMs + 15L, 20L), delayMs, action, this);
        } else {
            action.run();
        }
    }
    private int getActiveItem() {
        var player = Mc.player();
        if (player == null)
            return 0;
        ItemStack off = player.getOffhandItem();
        if (off.isEmpty())
            return 0;

        boolean m1 = matches(off, firstItem.getSelected(), 1);
        boolean m2 = matches(off, secondItem.getSelected(), 2);
        boolean m3 = thirdItemEnabled.getValue() && matches(off, thirdItem.getSelected(), 3);

        if (activeItemState == 1 && m1)
            return 1;
        if (activeItemState == 2 && m2)
            return 2;
        if (thirdItemEnabled.getValue() && activeItemState == 3 && m3)
            return 3;

        String offSig = getSignature(off);

        if (sig1 != null && !sig1.isEmpty() && offSig.equals(sig1) && m1)
            return 1;
        if (sig2 != null && !sig2.isEmpty() && offSig.equals(sig2) && m2)
            return 2;
        if (thirdItemEnabled.getValue() && sig3 != null && !sig3.isEmpty() && offSig.equals(sig3) &&
            m3)
            return 3;

        if (m1 && !m2 && !m3)
            return 1;
        if (m2 && !m1 && !m3)
            return 2;
        if (m3 && !m1 && !m2)
            return 3;

        if (m1)
            return 1;
        if (m2)
            return 2;
        if (m3)
            return 3;

        return 0;
    }
    private int findSlotForTarget(int target) {
        var player = Mc.player();
        if (player == null)
            return -1;
        var inv = player.getInventory();

        int reservedSlot = getTargetSlot(target);
        String targetSig = getTargetSig(target);
        String targetType = getTargetType(target);

        if (reservedSlot >= 0 && reservedSlot <= 35) {
            ItemStack stack = inv.getItem(reservedSlot);
            if (!stack.isEmpty()) {
                if (targetSig != null && !targetSig.isEmpty() &&
                    getSignature(stack).equals(targetSig)) {
                    return reservedSlot;
                }
                if (matches(stack, targetType, target) &&
                    !isSlotAssignedToOther(reservedSlot, target)) {
                    return reservedSlot;
                }
            }
        }

        if (targetSig != null && !targetSig.isEmpty()) {
            for (int i = 0; i <= 35; i++) {
                if (isSlotAssignedToOther(i, target))
                    continue;
                ItemStack stack = inv.getItem(i);
                if (getSignature(stack).equals(targetSig)) {
                    return i;
                }
            }
        }

        for (int i = 0; i <= 35; i++) {
            if (isSlotAssignedToOther(i, target))
                continue;
            ItemStack stack = inv.getItem(i);
            if (stack.isEmpty())
                continue;

            if (matches(stack, targetType, target)) {
                return i;
            }
        }

        return -1;
    }

    private String getTargetType(int index) {
        return switch (index) {
            case 1 -> firstItem.getSelected();
            case 2 -> secondItem.getSelected();
            case 3 -> thirdItem.getSelected();
            default -> "";
        };
    }

    private int getTargetSlot(int target) {
        return switch (target) {
            case 1 -> slot1;
            case 2 -> slot2;
            case 3 -> slot3;
            default -> -1;
        };
    }

    private String getTargetSig(int target) {
        return switch (target) {
            case 1 -> sig1;
            case 2 -> sig2;
            case 3 -> sig3;
            default -> null;
        };
    }

    private void setTargetSig(int target, String sig) {
        switch (target) {
        case 1 -> sig1 = sig;
        case 2 -> sig2 = sig;
        case 3 -> sig3 = sig;
        }
    }

    private void setTargetSlot(int target, int slot) {
        switch (target) {
        case 1 -> slot1 = slot;
        case 2 -> slot2 = slot;
        case 3 -> slot3 = slot;
        }
    }

    private boolean isSlotAssignedToOther(int slot, int target) {
        if (slot < 0)
            return false;
        if (target != 1 && slot1 == slot)
            return true;
        if (target != 2 && slot2 == slot)
            return true;
        if (thirdItemEnabled.getValue() && target != 3 && slot3 == slot)
            return true;
        return false;
    }

    private static String getSignature(ItemStack stack) {
        if (stack == null || stack.isEmpty())
            return "";
        String s = stack.getItem().toString() + "#" + stack.getHoverName().getString();
        if (stack.isEnchanted()) {
            s += "#" + stack.getEnchantments().toString();
        }
        return s;
    }

    private static boolean isNotPlayerHeadBall(ItemStack stack) {
        return !stack.getHoverName().getString().toLowerCase().contains("игрок");
    }

    private static boolean isSimpleStick(ItemStack stack) {
        String name = stack.getHoverName().getString().toLowerCase();
        return !name.contains("палка") && !name.contains("свиток") &&
            !name.contains("транспортировщик");
    }
    private boolean matches(ItemStack stack, String type, int target) {
        if (stack == null || stack.isEmpty())
            return false;

        return switch (type) {
            case TOTEM -> stack.is(Items.TOTEM_OF_UNDYING) && !stack.isEnchanted();
            case TALISMAN -> stack.is(Items.TOTEM_OF_UNDYING) && stack.isEnchanted();
            case SHIELD -> stack.is(Items.SHIELD);
            case BALL -> stack.is(Items.PLAYER_HEAD) && isNotPlayerHeadBall(stack);
            case GAPPLE -> stack.is(Items.GOLDEN_APPLE);
            case ENCHANTED_GAPPLE -> stack.is(Items.ENCHANTED_GOLDEN_APPLE);
            case STICK -> stack.is(Items.STICK) && isSimpleStick(stack);
            case CUSTOM -> matchesCustom(stack, target);
            default -> false;
        };
    }

    private boolean matches(ItemStack stack, String type) {
        return matches(stack, type, 0);
    }

    private boolean matchesCustom(ItemStack stack, int target) {
        if (target >= 1 && target <= 3) {
            String targetId = switch (target) {
                case 1 -> customItem1.getValue();
                case 2 -> customItem2.getValue();
                case 3 -> customItem3.getValue();
                default -> "";
            };
            return matchesCustomId(stack, targetId);
        }
        return matchesCustomId(stack, customItem1.getValue()) ||
            matchesCustomId(stack, customItem2.getValue()) ||
            (thirdItemEnabled.getValue() && matchesCustomId(stack, customItem3.getValue()));
    }

    private boolean matchesCustomId(ItemStack stack, String targetId) {
        if (targetId == null || targetId.trim().isEmpty())
            return false;
        String idStr = targetId.trim();
        Identifier id = BuiltInRegistries.ITEM.getKey(stack.getItem());
        return id.toString().equalsIgnoreCase(idStr) || id.getPath().equalsIgnoreCase(idStr);
    }

    private String getCustomButtonLabel(int target) {
        String id = switch (target) {
            case 1 -> customItem1.getValue();
            case 2 -> customItem2.getValue();
            case 3 -> customItem3.getValue();
            default -> "";
        };
        if (id == null || id.trim().isEmpty()) {
            return "Выбрать предмет";
        }
        Identifier identifier = Identifier.tryParse(id.contains(":") ? id : "minecraft:" + id);
        if (identifier != null && BuiltInRegistries.ITEM.containsKey(identifier)) {
            return BuiltInRegistries.ITEM.getValue(identifier)
                .getName(new ItemStack(BuiltInRegistries.ITEM.getValue(identifier)))
                .getString();
        }
        return id;
    }

    private String getTargetTypeName(int target) {
        String type = getTargetType(target);
        if (CUSTOM.equals(type)) {
            String label = getCustomButtonLabel(target);
            return label.equals("Выбрать предмет") ? "Свой предмет" : label;
        }
        return type;
    }
    private static int invToHandler(int invSlot) {
        return invSlot <= 8 ? invSlot + 36 : invSlot;
    }
}
