package cc.leonware.internal;

final class Options {
    static final class Flag {
        private final int id;
        Flag(int id) {
            this.id = id;
        }
        boolean getValue() {
            return Bridge.options[id] != 0;
        }
    }

    static final class Number {
        private final int id;
        Number(int id) {
            this.id = id;
        }
        double getValue() {
            return Bridge.options[id];
        }
        int getInt() {
            return Bridge.options[id];
        }
    }

    static final class Choice {
        private final int id;
        private final String[] choices;
        Choice(int id, String... choices) {
            this.id = id;
            this.choices = choices;
        }
        String getSelected() {
            return choices[Math.max(0, Math.min(choices.length - 1, Bridge.options[id]))];
        }
        boolean is(String value) {
            return getSelected().equals(value);
        }
    }

    static final class Multiple {
        private final int id;
        private final String[] choices;
        Multiple(int id, String... choices) {
            this.id = id;
            this.choices = choices;
        }
        boolean isSelected(String value) {
            for (int index = 0; index < choices.length; index++)
                if (choices[index].equals(value))
                    return (Bridge.options[id] & (1 << index)) != 0;
            return false;
        }
    }

    static final class Text {
        private final int index;
        Text(int index) {
            this.index = index;
        }
        String getValue() {
            return Bridge.customItems[index];
        }
    }

    static final class Key {
        private final int id;
        Key(int id) {
            this.id = id;
        }
        int getKey() {
            return id;
        }
        boolean isBound() {
            return Bridge.options[id] != 0;
        }
    }

    static boolean pressed(int id) {
        int bit = switch (id) {
            case 57 -> 0;
            case 58 -> 1;
            case 80 -> 2;
            case 81 -> 3;
            case 86 -> 4;
            case 87 -> 5;
            default -> -1;
        };
        return bit >= 0 && ((Bridge.actionBits | Bridge.actionPulses) & (1 << bit)) != 0;
    }
    static boolean justPressed(int id, boolean previous) {
        int bit = switch (id) {
            case 57 -> 0;
            case 58 -> 1;
            case 80 -> 2;
            case 81 -> 3;
            case 86 -> 4;
            case 87 -> 5;
            default -> -1;
        };
        return bit >= 0 && ((Bridge.actionPulses & (1 << bit)) != 0 || pressed(id) && !previous);
    }
}
