# Tests of the QSP engine

The tests are scenario files (`engine/*.qspt`) executed by a small runner
(`runner/qsp_test_runner.c`) against the public API of the library
(the default binding). Most of them are ported from
[qsp-wasm-engine](https://github.com/QSPFoundation/qsp-wasm-engine/tree/main/tests/engine);
where the expectation differs from the original test, the original is
commented in place (`wasm: ...`) with the reason.

## Building and running

```sh
cmake -B build -DBUILD_TESTS=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

Every `.qspt` file is registered as a separate CTest test (`engine.<name>`).
The runner can also be called directly: `build/tests/qsp-tests FILE.qspt...`
(a shared build for Windows puts it next to the DLL: `build/qsp-tests.exe`).
It prints the failed checks with the events recorded so far, and the
summary `N passed, M failed, K skipped`; the exit code is non-zero if
anything failed. The runner writes its files (`@save-file`) to the current
directory.

The tests require the default binding (`BUILD_JAVA=OFF`, `BUILD_WASM=OFF`).

## Format of `.qspt` files

A file is a sequence of tests. Lines starting with `//` and empty lines
between commands are ignored. Every command starts with `@` at the start
of the line. Commands marked as *block* take the following lines up to the
next `@`-line as their text; `@@` at the start of a block line stands for a
literal `@`, trailing empty lines and `//` lines are not part of the block.

The engine is reinitialized (`QSPTerminate`/`QSPInit` with the seed 0)
for every test; the game is built from the definitions and loaded right
before the first action of the test. Definitions that are never loaded
fail the test.

### Test and game definition

| Command | Meaning |
|---|---|
| `@test NAME` | starts a new test |
| `@src` *(block)* | code of location `test`; the game also gets an empty first location `start` (the same wrapper as `runTestFile()` in qsp-wasm-engine) |
| `@game` *(block)* | locations in the qsps format: `# name`, code lines, a line starting with `--` |
| `@module NAME` *(block)* | a separate game in the qsps format: the `INCLUDEGAME` callback (`INCLIB 'NAME'`, a save reopening its files) includes it with `QSPIncludeGameWorldFromData`, the engine binds the data to the requested file; the `OPENGAME` callback (`OPENQST 'NAME'`) loads it with `QSPLoadGameWorldFromData` |
| `@desc LOC` *(block)* | base description of location `LOC` |
| `@action LOC \| NAME [\| IMAGE]` *(block)* | base action of location `LOC`, the block is its code |
| `@skip REASON` | the test is skipped; the reason says why (e.g. `ENGINE BUG: ...`) |

### Replies of the "user"

| Command | Meaning |
|---|---|
| `@reply input TEXT` | queues a reply to `INPUT` (escapes `\n`, `\r`, `\\`) |
| `@reply version TEXT` | queues a reply to the version callback (`$QSPVER`) |
| `@reply menu N` | queues the item index chosen in `MENU` (`-1` closes the menu) |
| `@reply isplay 0/1` | queues a reply to the "is playing" callback |
| `@clock N` | sets the clock of the host to `N` milliseconds; the clock starts at 0 with the test and can't go back. The callback returns the time passed since its previous call, so `MSECSCOUNT` gives the time since the start of the test or since the last restart of the game |
| `@init-game CODE` | the `INITGAME` callback executes `CODE` with `QSPExecString`; an error stops the call that started the game |
| `@debug-exec CODE` | the `DEBUG` callback executes `CODE` with `QSPExecString`; the engine drops an error of this code and the game goes on |
| `@calc-buffer N` | the size of the buffer of `QSPCalculateStrExpression` in characters with the final zero (32K by default) |
| `@watch-msg-state` | every `MSG` callback also records the event `state curloc=LOC exec=LOCATION:LINE:LOCAL:ACTION` with `QSPGetCurLocation` & `QSPGetCurStateData` |
| `@watch-msg-code` | every `MSG` callback also records the executing code (`QSPGetCurStateCode`) as the events `code NUM: CODE`, or `code none` for -1 |
| `@watch-msg NAME` | every `MSG` callback also records the event `read NAME => VALUE`, the variable is read with `QSPGetVarValue` while the callback runs |

### Actions

| Command | API call |
|---|---|
| `@run [LOC]` | `QSPExecLocationCode` (default location `test`) |
| `@exec CODE` | `QSPExecString` |
| `@counter` | `QSPExecCounter` |
| `@set-input TEXT` | `QSPSetInputStrText` |
| `@user-input` | `QSPExecUserInput` |
| `@select-act N` / `@exec-act` | `QSPSetSelActionIndex` / `QSPExecuteSelActionCode` |
| `@select-obj N` | `QSPSetSelObjectIndex` |
| `@restart` | `QSPRestartGame` |
| `@seed N` | creates a new engine with `QSPInit(N)`: the game is loaded again, the state of the old engine is lost, the events and the slots of the saves are kept |
| `@remember NAME EXPR` | keeps the number `EXPR` in the runner, it outlives `@seed` |
| `@recall NAME` | assigns the remembered number to the variable `NAME` of the engine |
| `@save NAME` / `@load-save NAME` | `QSPSaveGameAsData` / `QSPOpenSavedGameFromData` into/from an in-memory slot |
| `@save-file FILE` / `@load-file FILE` | the same with a file in the current directory (the file is written only when the save succeeds) |
| `@include-module NAME` | `QSPIncludeGameWorldFromData` with the `@module NAME` outside of the callbacks: the host includes data on its own, it belongs to no file of the game |
| `@remove-included` | `QSPRemoveIncludedGameWorld`: removes the data the host included on its own |
| `@debug 0/1` | `QSPEnableDebugMode` |
| `@clear-events` | forgets the recorded events |

`SAVEGAME` and `OPENGAME` of the game use the in-memory slots too. A save
cancelled by `$ONGSAVE` (it moved to another location) is recorded as the
event `save_cancelled`.

An error of the engine is recorded as the event `error NAME` and must be
consumed with `@expect-error`; an unconsumed error fails the test at the
next action or at the end of the test. `NAME` is the `QSP_ERR_*` name
without the prefix.

### Checks

| Command | Checks |
|---|---|
| `@expect EXPR => VALUE` | value of a QSP expression, see below |
| `@expect-main TEXT` / `@expect-stat TEXT` | main / additional description (escaped) |
| `@expect-acts [a; b\|img]` / `@expect-objs [...]` | current actions / objects; an object shows ` => TITLE` when its title differs from the name |
| `@expect-selact N` / `@expect-selobj N` | selected action / object |
| `@expect-curloc NAME` | `QSPGetCurLocation`: the current location (`$CURLOC`), not the location executing code |
| `@expect-state LOCATION:LINE:LOCAL:ACTION` | `QSPGetCurStateData`: where the engine executes code, `LOCAL` is the line within the dynamic code (0 for top-level code); `:0:0:-1` when it's idle |
| `@expect-error NAME [(location 'L', line N, local N, action A) LINE]` | the pending error, by name or with its position: `line` is the top-level line, `local` the line within the dynamic code (`DYNAMIC`, `DYNEVAL`, a code value, the code executed by the API), 0 for top-level code, `LINE` its text (a prefix of the description is enough) |
| `@expect-event TEXT` / `@expect-no-event PREFIX` | an event was / no event starting with `PREFIX` was recorded |
| `@expect-count N PREFIX` | number of events starting with `PREFIX` |
| `@expect-events` *(block)* | the exact list of recorded events |
| `@expect-calc-str EXPR => VALUE` / `@expect-calc-num EXPR => VALUE` | `QSPCalculateStrExpression` / `QSPCalculateNumExpression` (they execute code like an action); `VALUE` is `?` when the call fails, an error of the engine is left pending |
| `@expect-version EXPR` | `QSPGetVersion`, `EXPR` is a QSP expression: `$QSPVER` gives the version of the engine when the host doesn't reply |
| `@expect-error-desc NAME TEXT` | `QSPGetErrorDesc` of the error `NAME` |
| `@expect-size NAME N` | `QSPGetVarValuesCount` |
| `@expect-index NAME KEY => N` | `QSPGetVarIndexByKey`, `KEY` is a QSP expression, `-1` when the key isn't found |
| `@expect-item NAME INDEX => VALUE [key KEY]` | `QSPGetVarValue` of the item with its key (`key` is left out when the item has no key); the value is read as it is, the engine ignores a type prefix of the name |
| `@expect-name NAME [TEXT]` | `QSPGetName` of `QSPGetNameIndex` without creating the name: the interned text, empty for a name the game never used |
| `@expect-locs [a; b]` | `QSPGetLocationNames` |
| `@expect-loc-acts LOC [a; b\|img]` | `QSPGetLocationActions`: the base actions of a location, `none` for a missing location |
| `@expect-loc-desc LOC TEXT` | `QSPGetLocationDesc` (escaped) |
| `@expect-loc-code LOC` *(block)* | `QSPGetLocationCode`, see below |
| `@expect-loc-act-code LOC N` *(block)* | `QSPGetLocationActionCode`: the code of the base action `N` |
| `@expect-act-code N` *(block)* | `QSPGetActionCode`: the code of the current action `N` |

The checks of the code compare the lines with the block, a line is
`NUM: CODE` (escaped, `NUM:` for an empty line), `NUM` is the number of the
line as the errors give it. The block `none` stands for the answer -1 of
the engine: no location, no action or no code. The lists are read
completely: the runner asks the engine for the number of the items first.

The arguments are checked strictly: a number has to be a whole integer
that fits an `int`, a list has to be in brackets, `@expect-event`,
`@expect-no-event`, `@expect-error` and `@expect-count` need a non-empty
text, and `@expect-events` takes no argument. A malformed check fails
the test.
`@expect` itself is always an expression check, so `@expect count => 2`
reads the variable `count`.

`@expect EXPR => VALUE` evaluates `QSPT_EXPECT_RESULT = (EXPR)` with
`QSPExecString` and compares the stored value (then the variable is
removed). `VALUE` is a QSP literal: a number, a string in single quotes
(`''` is a quote, `\n`, `\r`, `\\` are escapes), a tuple `[1, 'a']` or the
undefined value `?`. The type has to match: a name without a prefix gives
the value as it is, so `x => ?` checks that `x` has no value.
`readVariable('x')` of qsp-wasm-engine reads the value as it is, it's
written here as `x => ?` for a missing value; `readVariable('#x')` is
`#x => 0`, `readVariable('$x')` is `$x => ''`.

### Events

Callbacks are recorded with the names used by qsp-wasm-engine:
`main_changed [TEXT]`, `stats_changed [TEXT]`, `actions_changed [...]`,
`objects_changed [...]`, `msg TEXT`, `view [FILE]`, `system_cmd TEXT`,
`user_input [TEXT]`, `input TEXT`, `version [PARAM]`, `menu [...]`,
`wait N`, `timer N`, `play_file FILE VOLUME`, `is_play FILE`,
`close_file [FILE]`, `panel_visibility TYPE 0/1`, `open_game FILE`,
`include_game FILE`, `remove_game [FILE]`,
`init_game IS_NEW`,
`save_game [FILE]`, `load_save [FILE]`, `debug LOC:LINE:LOCAL:ACT CODE`,
`error NAME`. An argument in brackets is omitted when it's empty.
`panel_visibility` passes the `QSP_WIN_*` flags. The refresh callback
records the windows marked by `QSPGetWindowsChangedState`, or every window
when the refresh is forced, like `onRefresh()` of qsp-wasm-engine.
