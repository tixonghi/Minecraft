package cc.leonware.internal;

import io.netty.channel.Channel;
import io.netty.channel.ChannelDuplexHandler;
import io.netty.channel.ChannelHandlerContext;
import io.netty.channel.ChannelPromise;
import java.lang.invoke.MethodHandles;
import java.lang.invoke.VarHandle;
import java.nio.channels.ClosedChannelException;
import java.util.ArrayList;
import net.minecraft.network.Connection;
import net.minecraft.network.protocol.Packet;
import net.minecraft.network.protocol.game.*;

final class PacketBridge extends ChannelDuplexHandler {
    private static final String NAME = "leonware-native-packets";
    private static final VarHandle channel = field(Connection.class, "channel", Channel.class);
    private static final VarHandle entityId =
        field(ClientboundMoveEntityPacket.class, "entityId", int.class);
    private static volatile Channel installed;
    private volatile boolean enabled = true;

    record Event(ChannelHandlerContext context, Object packet, ChannelPromise promise, int kind,
                 int id, double x, double y, double z) {}

    private static VarHandle field(Class<?> owner, String name, Class<?> type) {
        try {
            return MethodHandles.privateLookupIn(owner, MethodHandles.lookup())
                .findVarHandle(owner, name, type);
        } catch (ReflectiveOperationException error) {
            throw new ExceptionInInitializerError(error);
        }
    }

    static void install() {
        var listener = Mc.mc().getConnection();
        Channel next = listener == null ? null : (Channel)channel.get(listener.getConnection());
        if (next == installed)
            return;
        remove();
        installed = next;
        if (next != null)
            next.eventLoop().execute(() -> {
                if (installed == next && next.isActive() && next.pipeline().get(NAME) == null)
                    next.pipeline().addBefore("packet_handler", NAME, new PacketBridge());
            });
    }

    static void remove() {
        Channel previous = installed;
        installed = null;
        if (previous == null)
            return;
        var handler = previous.pipeline().get(NAME);
        if (handler instanceof PacketBridge bridge)
            bridge.enabled = false;
        previous.eventLoop().execute(() -> {
            if (previous.pipeline().get(NAME) == handler && handler != null)
                previous.pipeline().remove(handler);
        });
    }

    @Override
    public void channelRead(ChannelHandlerContext context, Object packet) throws Exception {
        if (!enabled || Bridge.dispatchFeature(null, null, 11) == 0) {
            context.fireChannelRead(packet);
            return;
        }
        if (packet instanceof ClientboundBundlePacket bundle) {
            var forwarded = new ArrayList<Packet<? super ClientGamePacketListener>>();
            for (var part : bundle.subPackets())
                if (Bridge.dispatchFeature(event(context, part, null, true), null, 7) == 0)
                    forwarded.add(part);
            if (!forwarded.isEmpty())
                context.fireChannelRead(new ClientboundBundlePacket(forwarded));
            return;
        }
        if (Bridge.dispatchFeature(event(context, packet, null, true), null, 7) == 0)
            context.fireChannelRead(packet);
    }

    @Override
    public void write(ChannelHandlerContext context, Object packet, ChannelPromise promise)
        throws Exception {
        int result = !enabled || Bridge.dispatchFeature(null, null, 12) == 0
                         ? 0
                         : Bridge.dispatchFeature(event(context, packet, promise, false), null, 6);
        if (result == 0)
            context.write(packet, promise);
        else if (result == 2)
            promise.trySuccess();
    }

    @Override
    public void channelInactive(ChannelHandlerContext context) throws Exception {
        if (enabled)
            Bridge.dispatchFeature(null, null, 9);
        context.fireChannelInactive();
    }

    private static Event event(ChannelHandlerContext context, Object packet, ChannelPromise promise,
                               boolean inbound) {
        int kind = 0, id = -1;
        double x = Double.NaN, y = Double.NaN, z = Double.NaN;
        if (inbound) {
            if (packet instanceof ClientboundMoveEntityPacket move) {
                kind = 20;
                id = (int)entityId.get(move);
                x = move.getXa() / 4096.0;
                y = move.getYa() / 4096.0;
                z = move.getZa() / 4096.0;
            } else if (packet instanceof ClientboundTeleportEntityPacket move) {
                kind = 21;
                id = move.id();
                var position = move.change().position();
                x = position.x;
                y = position.y;
                z = position.z;
            } else if (packet instanceof ClientboundEntityPositionSyncPacket move) {
                kind = 21;
                id = move.id();
                var position = move.values().position();
                x = position.x;
                y = position.y;
                z = position.z;
            } else if (packet instanceof ClientboundSetEntityMotionPacket motion) {
                kind = 22;
                id = motion.id();
            } else if (packet instanceof ClientboundExplodePacket) {
                kind = 23;
            } else if (packet instanceof ClientboundPlayerPositionPacket ||
                       packet instanceof ClientboundRespawnPacket) {
                kind = 24;
            }
        } else if (Bridge.takeManaged(packet)) {
            kind = 11;
        } else if (packet instanceof ServerboundMovePlayerPacket move) {
            kind = 10;
            x = move.getX(Double.NaN);
            y = move.getY(Double.NaN);
            z = move.getZ(Double.NaN);
        } else if (packet instanceof ServerboundContainerClickPacket ||
                   packet instanceof ServerboundContainerButtonClickPacket ||
                   packet instanceof ServerboundSetCreativeModeSlotPacket ||
                   packet instanceof ServerboundContainerSlotStateChangedPacket) {
            kind = 14;
        } else if (packet instanceof ServerboundContainerClosePacket) {
            kind = 15;
        } else if (packet instanceof ServerboundInteractPacket ||
                   packet instanceof ServerboundSetCarriedItemPacket ||
                   packet instanceof ServerboundSwingPacket ||
                   packet instanceof ServerboundUseItemOnPacket ||
                   packet instanceof ServerboundUseItemPacket ||
                   packet instanceof ServerboundContainerClickPacket ||
                   packet instanceof ServerboundPlayerActionPacket) {
            kind = 11;
        } else if (packet instanceof ServerboundAcceptTeleportationPacket) {
            kind = 13;
        } else if (packet.getClass().getPackageName().equals(
                       "net.minecraft.network.protocol.game")) {
            kind = 12;
        }
        return new Event(context, packet, promise, kind, id, x, y, z);
    }

    static void replay(Object value, boolean deliver) {
        Event event = (Event)value;
        Runnable action = () -> {
            if (!deliver) {
                if (event.promise != null)
                    event.promise.trySuccess();
            } else if (!event.context.channel().isActive()) {
                if (event.promise != null)
                    event.promise.tryFailure(new ClosedChannelException());
            } else if (event.promise != null) {
                event.context.writeAndFlush(event.packet, event.promise);
            } else {
                event.context.fireChannelRead(event.packet);
            }
        };
        if (event.context.executor().inEventLoop())
            action.run();
        else
            event.context.executor().execute(action);
    }
}
