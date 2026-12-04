## ct: ask the user in CowTerm and tell them when work is done

`ct` is CowTerm's command line. From inside a CowTerm pane it opens a window on
the user's screen that floats over everything and names the pane that asked,
then waits for the answer. The user is usually in another pane and will not see
your transcript, so ask with `ct` instead of AskUserQuestion or stopping with a
question in the transcript.

### Asking a question: `ct notify-user`

```bash
answer=$(ct notify-user --title "tamber-web · fix-auth" \
  --content "Tests pass. Merge?" --options "merge" "wait")
ct notify-user --content "Keep the modal or go inline?" \
  --options "modal" "inline"
```

It blocks until the user answers and prints the chosen option, or the typed
text, on one line. Every window has a box to type an answer in, so the user is
never held to your options: expect free text back and act on it. Give
`--options` when the answer is likely a choice; without it the window has a
single OK. The flag is `--content`, not `--context`. Without `--title` the
window's heading is the pane's name; with it, the title is the heading and the
pane's name goes under it. When CowTerm is not the app in front it also posts a
notification. Several asks at once get a window each.

### Announcing finished work

Announce every completed piece of work (a fix installed, a PR merged or opened,
a task finished) with a single OK, run in the background so it does not block:

```bash
ct notify-user --title "<project> · <branch>" \
  --content "<what landed; relaunch if needed>" --options "ok" &
```

### Showing a page: `ct show-user`

```bash
ct show-user page.html --title "tamber-web · pick a layout"
```

It shows one self-contained HTML file of at most 2 MiB (inline its CSS,
scripts and images) in a CowTerm window of its own, for an explainer or a
question with buttons, sliders or a diagram. The page's script gets
`window.cowterm`; calling `cowterm.respond({ choice: "inline" })` closes the
window, and `ct` prints the value as one line of JSON. Any JSON-serialisable
value works. The window does not take the keyboard until the user clicks it.
CowTerm on Linux and the phone show no pages: there the page counts as closed.

### Which pane asks

Every CowTerm pane's shell sets `$COWTERM_PANE` to its id, and both commands
use it, so no flag is needed inside CowTerm. `--pane <id>` overrides it. Inside
tmux, `ct` ignores `$COWTERM_PANE` (tmux hands every session the value from
whichever pane started its server) and names the CowTerm pane showing its tmux
session, the one typed in last if several do. When no CowTerm pane shows the
session, the window still opens, with no Show pane button. In a pane on a
remote machine, `ct` there reaches the CowTerm window showing that pane over
ssh, so the same commands work.

### Exit codes

Both commands exit 0 answered; 1 dismissed or the window closed, with nothing
printed; 2 usage error, including no pane (outside tmux, no `$COWTERM_PANE` and no `--pane`),
or for `show-user` a page that cannot be read or is over 2 MiB; 4 CowTerm not
running or gone before an answer. On 4, fall back to AskUserQuestion. Killing
`ct` (Ctrl-C) closes its window.

### The clipboard: `ct copy` and `ct paste`

```bash
git diff | ct copy
ct paste > notes.txt
```

They work like pbcopy and pbpaste, on the clipboard of the machine whose
CowTerm window shows the pane, so they work in a pane on a remote machine too.
`ct copy` reads standard input to its end and puts it on that clipboard byte
for byte, trailing newline included. `ct paste` writes the clipboard's text to
standard output byte for byte, adding nothing; when the clipboard holds no
text it prints nothing and exits 0. Neither takes arguments. Each carries at
most 64 MiB. Both exit 0 done; 1 the clipboard refused the text, or its text
is over 64 MiB for `ct paste`; 2 an argument was given, or standard input is
over 64 MiB for `ct copy`, which then copies nothing; 4 CowTerm not running.

### Other commands

`ct help` lists every command, and `ct docs` prints this text. `ct pane-state`,
`ct bridge`, `ct push-relay`, `ct install-remote` and `ct update-remotes` are
run by CowTerm, by Claude Code's hooks or by the user, not by agents.
