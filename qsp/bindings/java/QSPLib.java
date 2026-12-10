package com.libqsp.jni;

public abstract class QSPLib {
    public enum Error {
        INTERNAL, /* = 10 */
        MEMORY,
        DIVBYZERO,
        TYPEMISMATCH,
        CALLDEPTH,
        COMPLEXEXPRESSION,
        CANTLOADFILE,
        GAMENOTLOADED,
        COLONNOTFOUND,
        ENDNOTFOUND,
        CANTINCFILE,
        CANTADDACTION,
        CANTADDOBJECT,
        CANTADDMENUITEM,
        CANTPLAYFILE,
        LOCNOTFOUND,
        LABELNOTFOUND,
        INCORRECTVARNAME,
        INCORRECTFIELDNAME,
        DUPLICATEFIELD,
        QUOTNOTFOUND,
        BRACKETNOTFOUND,
        SYNTAX,
        UNKNOWNACTION,
        ARGSCOUNT,
        TOOMANYVARS,
        INCORRECTREGEXP,
        CODENOTFOUND,
        LOOPWHILENOTFOUND
    }

    public final class Window {
        public static final int MAIN  = 1 << 0;
        public static final int VARS  = 1 << 1;
        public static final int ACTS  = 1 << 2;
        public static final int OBJS  = 1 << 3;
        public static final int INPUT = 1 << 4;
        public static final int VIEW  = 1 << 5;

        private int value;

        public Window() {
            this.value = 0;
        }

        public Window(int value) {
            this.value = value;
        }

        public int getValue() {
            return value;
        }

        public boolean isSet(int flags) {
            return (value & flags) == flags;
        }

        public Window set(int flags) {
            value |= flags;
            return this;
        }

        public Window clear(int flags) {
            value &= ~flags;
            return this;
        }
    }

    public class ListItem {
        public String name;
        public String image;
    }

    public class ObjectItem {
        public String name;
        public String title;
        public String image;
    }

    public static class Variant {
        public static final int UNDEF  = 0;
        public static final int TUPLE  = 1;
        public static final int NUM    = 2;
        public static final int BOOL   = 3;
        public static final int STR    = 4;
        public static final int CODE   = 5;

        public int type;
        public long num;
        public String str;
        public Variant[] tuple;
        public String[] names; /* field names (null for unnamed item), null when no item has a name */

        public Variant() {
            this.type = UNDEF;
        }

        public Variant(long num) {
            this.type = NUM;
            this.num = num;
        }

        public Variant(String str) {
            this.type = STR;
            this.str = str;
        }

        public Variant(Variant... tuple) {
            this.type = TUPLE;
            this.tuple = tuple;
        }

        public Variant(String[] names, Variant[] tuple) {
            this.type = TUPLE;
            this.tuple = tuple;
            this.names = names;
        }
    }

    public class VarItem {
        public Variant value;
        public Variant key; /* UNDEF if the item has no key */
    }

    public class ExecutionState {
        public String loc;
        public int actIndex;
        public int lineNum;
        public int intLineNum;
    }

    public class ErrorInfo {
        public int errorNum; /* Error.ordinal() + 10 */
        public String errorDesc;
        public String locName; /* location name */
        public int actIndex; /* index of the base action */
        public int topLineNum; /* top-level line within the game code */
        public int intLineNum; /* line within the internal code, 0 for top-level code */
        public String intLine; /* the executing line */
    }

    static {
        System.loadLibrary("qsp");
        // System.load("libqsp.so");
    }

    // Main API
    public native boolean init(int seed);
    public native void terminate();

    public native void enableDebugMode(boolean isDebug);
    public native ExecutionState getCurrentState();
    public native String getCurrentLocation();
    public native String getVersion();
    public native String getCompiledDateTime();
    public native String getMainDesc();
    public native String getVarsDesc();
    public native boolean setInputStrText(String value);
    public native ListItem[] getActions();
    public native boolean setSelActIndex(int index, boolean toRefreshUI);
    public native boolean execSelAction(boolean toRefreshUI);
    public native int getSelActIndex();
    public native ObjectItem[] getObjects();
    public native boolean setSelObjIndex(int index, boolean toRefreshUI);
    public native int getSelObjIndex();
    public native int getWindowsChangedState(); /* Window bit flags */
    public native void showWindow(int type /* Window bit flags */, boolean toShow);
    public native int getVarValuesCount(String name);
    public native int getVarIndexByKey(String name, Variant key);
    public native VarItem getVarValue(String name, int index);
    public native String convertValueToString(Variant value);
    public native long getNumVarValue(String name, int index);
    public native String getStrVarValue(String name, int index);
    public native boolean execString(String code, boolean toRefreshUI);
    public native String calculateStrExpr(String expression, boolean toRefreshUI);
    public native long calculateNumExpr(String expression, boolean toRefreshUI);
    public native boolean execLocationCode(String name, boolean toRefreshUI);
    public native boolean execCounter(boolean toRefreshUI);
    public native boolean execUserInput(boolean toRefreshUI);
    public native ErrorInfo getLastErrorData();
    public native String getErrorDesc(int errorNum);

    public native boolean loadGameWorldFromData(byte[] data);
    public native boolean loadGameWorldFromFD(int fileDescriptor);

    public native boolean includeGameWorldFromData(byte[] data);
    public native boolean includeGameWorldFromFD(int fileDescriptor);
    public native void removeIncludedGameWorld();

    public native byte[] saveGameAsData(boolean toRefreshUI);
    public native boolean saveGameByFD(int fileDescriptor, boolean toRefreshUI);

    public native boolean openSavedGameFromData(byte[] data, boolean toRefreshUI);
    public native boolean openSavedGameFromFD(int fileDescriptor, boolean toRefreshUI);

    public native boolean restartGame(boolean toRefreshUI);

    // Callbacks
    public void onDebug(String str) {}
    public boolean onIsPlayingFile(String file) { return false; }
    public void onPlayFile(String file, int volume) {}
    public void onCloseFile(String file) {}
    public void onShowImage(String file) {}
    public void onShowWindow(int type /* Window bit flags */, boolean toShow) {}
    public int onShowMenu(ListItem[] items) { return -1; }
    public void onShowMessage(String text) {}
    public void onRefreshInt(boolean isForced, boolean isNewLoc) {}
    public void onSetTimer(int msecs) {}
    public void onSetInputStrText(String text) {}
    public void onSystem(String cmd) {}
    public void onOpenGame(String file) {}
    public void onIncludeGame(String file) {}
    public void onRemoveGame(String file) {}
    public void onInitGame(boolean isNewGame) {}
    public void onOpenGameStatus(String file) {}
    public void onSaveGameStatus(String file) {}
    public void onSleep(int msecs) {}
    public int onGetMsCount() { return 0; }
    public String onInputBox(String text) { return ""; }
    public String onVersion(String param) { return ""; }
}
