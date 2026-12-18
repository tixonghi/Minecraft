package cc.leonware.internal;

import java.util.Collection;
import java.util.LinkedHashMap;
import java.util.Locale;

final class FriendManager {
    private static final FriendManager INSTANCE = new FriendManager();
    private final LinkedHashMap<String, String> friends = new LinkedHashMap<>();
    private String imported = "";

    static FriendManager getInstance() {
        return INSTANCE;
    }
    boolean isFriend(String name) {
        return friends.containsKey(name.toLowerCase(Locale.ROOT));
    }
    void synchronize() {
        String text = Bridge.friends;
        if (text.equals(imported))
            return;
        friends.clear();
        for (String name : text.split("\n")) {
            name = name.trim();
            if (!name.isEmpty())
                friends.put(name.toLowerCase(Locale.ROOT), name);
        }
        imported = text;
    }
    void add(String name) {
        friends.put(name.toLowerCase(Locale.ROOT), name);
        publish();
    }
    void remove(String name) {
        friends.remove(name.toLowerCase(Locale.ROOT));
        publish();
    }
    Collection<String> getAll() {
        return friends.values();
    }
    void clear() {
        friends.clear();
        imported = "";
    }
    private void publish() {
        String text = String.join("\n", friends.values());
        if (text.getBytes(java.nio.charset.StandardCharsets.UTF_8).length >= 4096) {
            friends.remove(friends.lastEntry().getKey());
            Bridge.notice("Список друзей заполнен");
            return;
        }
        Bridge.friends = text;
        imported = text;
        Bridge.friendChanges++;
    }
}
