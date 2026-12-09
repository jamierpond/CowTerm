<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="Art/Logo/CowTermWordmark-dark.svg">
    <img src="Art/Logo/CowTermWordmark-light.svg" alt="]=(:) CowTerm" width="420">
  </picture>
</p>

> This is a vibe-coded app for my personal productivity, it is not intended for other people or to represent great engineering work. Use at your own risk!

<div align="center">

<img src="Terminal/Icon.png" alt="CowTerm" width="180" />

# CowTerm

**A GPU-accelerated terminal emulator and session manager.**

</div>

Every visible pixel — glyphs, backgrounds, cursor, selection — is composited
on the GPU from a CoreText glyph atlas. Sessions, the fuzzy palette, MRU
ordering and ring-back notifications replace the tmux-sessionizer workflow.

## Build

CowTerm is a standalone [eacp](https://github.com/eyalamirmusic/eacp) app. It
pulls eacp, [emberstore](https://github.com/tamber-inc/emberstore) and the rest
of its dependencies with [lockstep](https://github.com/jamierpond/lockstep),
which pins each one in `lockstep.lock` to a commit and a hash of its files, so
every machine builds the same sources. No monorepo checkout required:

```bash
cmake -S . -B build -G Ninja
cmake --build build --target CowTermApp
open build/Terminal/CowTerm.app
```

The `CowTermDaemon` binary is built and copied into the app bundle
automatically. To build against a local eacp checkout instead of fetching it,
pass `-DLOCKSTEP_eacp_SOURCE=/path/to/eacp`.

Branch-pinned dependencies (Rudder and emberstore at `main`) stay at their
locked commit until `just update-deps`, which moves every package to where its
branch or tag points now and rewrites `lockstep.lock`; commit the result.

### Where the code lives

- `Lib/Emulator` (`CowTerm::Emulator`): bytes in, screen state out. Parser, screen, scrollback, reflow.
- `Lib/Shell` (`CowTerm::Shell`): the process behind a pane, the PTY and the `Shell` interface.
- `Lib/TerminalView` (`CowTerm::TerminalView`): draws an emulator and handles keys, mouse, scrolling and copy mode. Links Emulator and Shell.
- `Lib/Multiplexer` (`CowTerm::Multiplexer`): panes that outlive the app. The daemon protocol and client, remote hosts over ssh, `ct bridge`, config. Links Emulator and Shell, never TerminalView, so the headless build has no graphics.
- `Terminal/` is the app's own UI, `Daemon/` is `CowTermDaemon`, `Remote/` is the headless `ct`.

### macOS privacy permissions

macOS remembers Accessibility, Full Disk Access and the other privacy grants
against the responsible app's signature (for a terminal that's CowTerm, for
every command it runs). A build is ad-hoc signed, and an ad-hoc signature names
that exact build, so a development build's grants re-prompt after each rebuild.
`just run` resets Accessibility before launching for that reason, so the prompt
is real rather than a stale switch in System Settings.

`just install` (`scripts/install-mac-app.sh`) takes a lock so two installs
never cross, refuses a checkout mid-rebase or one that moved during the build,
configures and builds once, then signs and checks a staged copy (valid
signature, the expected identity, `--version` naming the commit) and swaps it
into place in one rename. It never stops the daemon, so every shell keeps
running, and prints the commit it installed and whether the tree was dirty.
`just test-install-mac-app` tests it against a scratch prefix.

It signs the installed CowTerm.app with one certificate
(`scripts/sign-mac-app.sh`; the justfile's `mac_signing_identity`, or
`COWTERM_SIGNING_IDENTITY`), so its designated requirement names the
certificate and the bundle id rather than the build, and its grants survive the
next install. Without that certificate it installs ad-hoc signed, as before,
and says so. Signing adds under half a second and needs no network.

Purpose strings in
CowTerm's plist let macOS explain camera, microphone, system-audio, automation
and other requests made by commands you run; they never grant anything without
your consent.

### The permissions panel

CowTerm > Permissions… (also in the tray menu) lists every macOS privacy grant
CowTerm asks for, with live status: Accessibility, Full Disk Access,
Automation, Desktop/Documents/Downloads and Notifications.
Commands in a CowTerm shell are charged to CowTerm, so these are what they get.
Grant shows macOS's prompt where there is one, else opens the exact System
Settings pane; for lists that take an app, drag CowTerm's icon from the panel
into them. It checks once a second only while open. After a reset its Relaunch
button quits normally (the daemon keeps every shell) and reopens CowTerm.

Full Disk Access is required: while the shells lack it, CowTerm locks its
panes (keys to them are dropped, so nothing can be typed and no pane opened)
and keeps this panel open with a notice naming the missing grant and its fix,
and unlocks within a second of the grant working. The daemon answers for Full
Disk Access, because macOS judges the shells by the daemon that holds them; a
daemon too old to answer leaves it to the window. A grant is required when its
entry in `getCowTermGrants()` sets `required`.

Reset all permissions… (or `CowTerm --reset-permissions [service]` from any
shell) runs `tccutil reset All` for CowTerm's bundle id. Notifications aren't
TCC, so a reset leaves them alone.

### `ct`

`ct` is the CowTerm executable's CLI mode (`ct notify-user`, `ct show-user`,
`ct version`).
`ct --version` prints the version and the commit it was built from, e.g.
`ct 0.1.0+f30059f` (`.dirty` on the end for uncommitted changes).
`ct crashes list` prints this machine's CowTerm and CowTermDaemon crash reports
nobody has marked fixed, grouped by where they happened, newest first.
`just install` symlinks it to `~/.local/bin/ct`. Screen capture lives in the
separate `screencap` tool.

## Keys

| Key | Action |
| --- | --- |
| `Ctrl+A f` (or `Cmd+K` / `Cmd+T`) | Open the palette |
| `Ctrl+W` (in the palette) | Delete the word behind the caret |
| `Ctrl+A i` | dv (DiffView) popup in the active pane's directory |
| `Ctrl+A p` | Lazygit popup in the active pane's directory |
| `Ctrl+A "` | Split pane below (in the pane's directory) |
| `Ctrl+A %` | Split pane right (in the pane's directory) |
| `Ctrl+A h/j/k/l` | Focus pane in direction |
| `Ctrl+A x` | Close the active pane (last pane ends the session) |
| `Ctrl+A z` | Zoom / unzoom the active pane |
| `Ctrl+A o` | Cycle pane focus |
| `Ctrl+A g` | Open the active pane's repository on GitHub, in this machine's browser |
| `Ctrl+A r` | Open the pull request for the active pane's branch, or GitHub's form to open one |
| `Ctrl+A c` | Every machine's Claude sessions |
| `Ctrl+A v` | Flip the active pane between its terminal and its Claude chat |
| `Cmd+N` | New session in the active pane's directory |
| `Ctrl+A 1..9` (or `Cmd+1..9`) | Switch to session by index |
| `Ctrl+A Ctrl+A` | Send a literal `Ctrl+A` to the shell |
| `Cmd+C` / `Cmd+V` | Copy selection / paste (bracketed) |
| `Cmd++` / `Cmd+-` | Font size |
| `Shift+PageUp/PageDown/Home/End` | Scrollback |

Pane layouts (splits, ratios, per-pane directories) persist and restore with
the session. Splits open in the pane's live working directory, read from the
kernel — no shell integration required.

## The palette

One overlay, everything fuzzy-searchable (Grazer-style scoring + MRU):

- **Open sessions** first, most-recently-used first. Sessions running a
  Claude Code conversation show `✳`, its title, and a `claude` badge — and
  match the query "claude".
- **Projects** below: depth-1 directories under `searchDirs` (hidden ones
  too, so `~/.config` is a hit), Enter spawns a session there (or switches
  if one exists).

Type to rank; `Enter` opens, `Esc` closes, arrows or `Ctrl+P/N` move.

## The dv and lazygit popups

`Ctrl+A i` opens dv, and `Ctrl+A p` opens lazygit, full-window over the current
session, in the active pane's directory — tmux's
`display-popup -E -w 100% -h 100% dv`. Quit the program (`q`) and the popup is
gone with focus back where it was; `Ctrl+A i` or `Ctrl+A p` again
force-dismisses. The command runs through your login shell
(`$SHELL -c`), so PATH and `$EDITOR` apply: lazygit's `e` opens nvim inside
the popup's own PTY, edit, `:q`, and you're back in lazygit. The popup's
shell is in-process and ephemeral — it never goes to the session daemon.

## GitHub pages

`Ctrl+A g` opens the active pane's repository on GitHub and `Ctrl+A r` the pull
request for its branch, both in the browser of the machine the app runs on,
even when the pane lives on another host. The app reads `origin`, the branch
and `origin/HEAD` with git in the pane's folder: directly for a local pane,
over one `ssh <host>` call for a remote one. `Ctrl+A r` asks `gh pr view` there
when `gh` is installed and logged in; otherwise, or when the branch has no pull
request, it opens GitHub's form for a new one (`compare/<default>...<branch>`),
which creates nothing until you submit it. A folder outside a repository, an
origin off GitHub, a detached HEAD or the default branch posts a notification
saying so and opens nothing.

## Claude sessions

`Ctrl+A c` lists every Claude session on this machine and every `searchDirs`
host, newest first. Each row says what the session is doing (working, waiting
on you, needs input, idle, not running, each with its own glyph), its title,
machine, folder and last activity, and `▣ in a pane` when its claude runs in
one of CowTerm's panes. Enter on such a row jumps to its pane; Tab, or Enter
on any other row, reads its chat. `Ctrl+A v` over a pane running claude flips
straight to its chat, and again (or the Terminal button) back. The chat is
read-only: prompts and permission answers still go in the terminal. On the
phone it is Claude sessions in the pane screen's menu.

The sessions come from `claude-agent-host --stdio` (ClaudeCodeCpp) on each
machine: a child process here, `ssh <host>` elsewhere, an ssh channel inside
the app on the phone. A machine without it is one line in the list saying so.
A session is matched to its pane by the daemon's `pane-processes` answer: the
pane whose shell has the claude under it, or, for a claude in tmux, the pane
running a tmux client attached to its tmux session. Only the Mac and iPhone
apps build this (`COWTERM_CLAUDE_CHAT`); ct, the daemon and the Linux and
Windows builds never fetch ClaudeCodeCpp.

## Ring-back notifications

Anything inside a session can post a desktop notification; clicking it
activates the app and jumps straight to that session:

```bash
printf '\033]9;CI green — come back\007'          # OSC 9
printf '\033]777;notify;Build;finished\007'        # OSC 777
```

Notifications from the session you're actively looking at are suppressed.
Wire it to Claude Code with a `Stop` hook that prints the sequence, and the
"Claude finished → notification → click → you're back in that pane" loop is
closed.

## Asking the user (`ct notify-user`)

An agent in a pane can stop and ask. The running app opens a small window that
floats over everything, naming the pane (click the header or **Show pane** to
jump to it), and `ct` blocks until the user answers. When CowTerm is not the
app in front it also posts a notification; clicking that jumps to the pane too.

```
ct notify-user --content "xyz done, requires your input"
ct notify-user --content "foo bar" --options "this one" "that one"
ct notify-user --pane <pane-id> --content "..."
ct notify-user --title "tamber-web · fix-auth" --content "..."
```

Every window has a box to type an answer in, whatever options it offers; Return
sends what was typed. With no `--options` the window has a single OK.
Several asks at once get a window each, cascaded.

- stdout: the chosen option, or the typed answer, on one line.
- exit 0 answered; 1 dismissed (Esc, Dismiss or the close button), nothing printed;
  2 usage error; 4 CowTerm not running or gone before an answer.
- Killing `ct` (Ctrl-C) closes its window.
- The pane: every pane's shell has `COWTERM_PANE` set to its id, so no flag is
  needed inside CowTerm; `--pane` overrides it. Inside tmux the variable is
  whatever the tmux server inherited from the pane that started it, so `ct`
  runs `tmux list-clients` for its own session and asks the daemon
  (`pane-processes`) which pane runs one of those clients, picking the client
  with the latest input. With no such pane the window opens without Show pane
  (`just check-asking-pane-in-tmux` checks this on a separate instance).
  A pane id CowTerm has no open pane for gets the same window, saying so.

From Claude Code:

```sh
answer=$(ct notify-user --content "Tests pass. Merge?" --options "merge" "wait")
[ "$answer" = "merge" ] && gh pr merge
```

## Showing the user a page (`ct show-user`)

An agent can write a web page (an explainer, or a question with buttons,
sliders or a diagram to click) and show it in a CowTerm window of its own,
titled after the pane that asked. Like the notify-user window it floats over
everything without taking the keyboard, so keys typed elsewhere never land in
the page; click it to use it. `ct` blocks until the page answers or the window
is closed.

```
ct show-user docs/examples/show-user-choice.html
ct show-user page.html --title "tamber-web · pick a layout"
ct show-user page.html --pane <pane-id>
```

The page is one self-contained HTML file of at most 2 MiB, read where `ct`
runs (inline its CSS, scripts and images). Its script gets `window.cowterm`:

```js
cowterm.respond({ choice: "inline", confidence: 0.8 });
```

- stdout: the value given to `cowterm.respond`, as one line of JSON; the window
  then closes. Any JSON-serialisable value works.
- exit 0 answered; 1 window closed without an answer, nothing printed; 2 usage
  error, or a page that cannot be read or is over 2 MiB; 4 CowTerm not running
  or gone before an answer.
- Killing `ct` (Ctrl-C) closes its window. `--pane` and `COWTERM_PANE` work as
  for `ct notify-user`.
- The page shows on the Mac or Windows machine whose CowTerm window shows the
  pane, also for a remote pane (through `ct bridge`). The phone does not show
  pages, and neither does CowTerm on Linux, which has no web view: there the
  page counts as closed (exit 1).

`docs/examples/show-user-choice.html` is a working example, and
`just check-show-user` proves the whole route on a separate development
instance without anyone clicking.

## Config — `~/.config/cowterm.json`

```json
{
    "searchDirs": ["~/projects", "~/projects/mayk-it", "~"],
    "font": "JetBrains Mono",
    "fontSize": 13,
    "theme": "rosepine"
}
```

Unknown keys are ignored; missing keys keep defaults. Themes: `rosepine`,
`tokyonight`. JetBrains Mono ships embedded in the binary (ResEmbed) and is
registered with CoreText at startup — no font install needed.

## The shell

macOS/Linux panes run your login shell (`$SHELL`). Windows panes come up as
the **Visual Studio Developer PowerShell**: CowTerm launches `pwsh`/`powershell`
and runs `Enter-VsDevShell` at startup (locating the install with `vswhere`),
so the MSVC toolchain — `cl`, `link`, `cmake`, `ninja` — is on `PATH` in every
pane, just like the "Developer PowerShell for VS" profile. When no Visual
Studio install is found it falls back to an ordinary PowerShell prompt; set
`COWTERM_NO_DEVSHELL=1` to opt out even when one is.

## The session daemon (real tmux mode)

Shells don't belong to the GUI: a headless `CowTermDaemon` (bundled next to
the app binary, launched on demand) owns every PTY and the app attaches over
eacp IPC (`IPC::Messenger`, name `cowtermd`). Quit, crash, or update the
app and the shells keep running; the next launch re-adopts each pane by its
persisted `shellId`, replays the daemon's 256K output buffer through the
parser, and nudges the winsize so full-screen apps repaint. Killing the app
with SIGKILL loses nothing.

Tray → "Quit (shells keep running)" (or `Cmd+Q`) detaches; "Kill everything
& quit" tears the server down. If the daemon can't be reached the app falls
back to in-process shells transparently. The daemon retires itself after a
minute with no shells and no client.

## Background mode

Closing the window does not quit: the app keeps running with every shell
alive (the window just hides), tmux-server style. Get back via the menu-bar
tray icon's Show CowTerm, by clicking the Dock icon, or by clicking any
ring-back notification. Only an explicit Quit (`Cmd+Q`, tray →
Quit, or closing the last shell) tears sessions down.

## State

Open sessions and MRU stamps persist via
[emberstore](https://github.com/tamber-inc/emberstore) under
`~/Library/Application Support/tamber/cowterm/`. Relaunching restores
the workspace: sessions and pane layouts restore, and panes whose shells
still live in the daemon reconnect to them.

## Not yet

Scrollback search, a
single-instance guard (two GUIs racing the same saved state can duplicate
session names), and finishing the Windows backends are next.
