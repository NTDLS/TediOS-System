# Showing a running console in a form

A plan. Of it, the kernel calls, `HostedConsole::Attach()` and the two members of `PROCESSINFO` are written, with a test in `TestApps\ConsoleAttach`. The form of
`cmd` and TaskMan are not.

## The goal

In TaskMan, a double click or "Bring to front" on an application with a console of its own opens that console in a form on the desktop, instead of switching the
whole screen to it. Closing the form only hides the console again: the application goes on.

## What is there already

The kernel can [host a console](../Forms/Design.md#consoles-in-a-form): `cmd` starts the shell with `SYS_CONSOLE_START`, and a
[ConsoleView](../Controls/ConsoleView.md) displays it. A thread that waits for a key looks again where its keys come from, so a program does not notice that it is
hosted. Two things are missing:

- A console can only be hosted from the moment that its process starts.
- When the host ends, the kernel ends what runs on its consoles.

## What "Bring to front" does

| The application | What happens |
|---|---|
| Has a form | The form is activated, as now |
| Is on a console that a form displays, like in `cmd` | That form is activated |
| Is on a console of its own, in text mode | `cmd /ATTACH <id>` opens it in a form |
| Uses graphics on the whole screen | A yes or no message box says that Alt+F1 returns to the desktop, then the screen switches |
| Is on the console of the first shell | The same message box |
| Is on a console that another system displays (SSH, remote desktop), or whose text goes into a pipe | A message says so. Nothing switches |

## The kernel

Two new system calls at the end of the console group, as in [Changing the kernel](Extending.md#a-new-system-call). `TEDIOS_ABI_MINOR` goes up by one.

| Call | What it does |
|---|---|
| `SYS_CONSOLE_ATTACH` `(uint uProcessId, uint *pId)` | The caller becomes the host of the console that this process is on. Gives back the id for the other `SYS_CONSOLE_*` calls, which is the process that the console was started for |
| `SYS_CONSOLE_DETACH` `(uint uId)` | Lets go of an attached console. Its processes go on |

Attaching fails for the first console, a desktop, a console that has a host, one in graphics mode, one whose text goes into a pipe, and one without a process.
The check and the change happen under `gDisplayLock`, so that two hosts can not get the same console.

A console remembers that it was attached (`bAttached` in `VCONSOLE`). That changes what happens at the end:

| When | A console that was started by its host | An attached one |
|---|---|---|
| The host ends, also because the desktop ends | Its processes are ended | It is detached |
| Its process exits | The host keeps the text | The same. If the host ends or detaches, it is freed |

Detaching clears `bHosted` and `uHostId`, drops the keys of the host that were not read and what is still to be pasted, and ends the history
(`TextConsole::EndHosting()`). `uHome` is set as in `StartHosting()` when attaching, so that graphics go back to the desktop.

For TaskMan, `PROCESSINFO` gets two numbers from its `uReserved`, so that older applications keep running:

| Field | What it says |
|---|---|
| `uConsoleHost` | The process that displays its console, 0 for none |
| `uConsoleFlags` | `PROCESSCONSOLE_ATTACHABLE`, `PROCESSCONSOLE_GRAPHICS`, `PROCESSCONSOLE_ELSEWHERE` (another system or a pipe) |

## The applications

| Where | What |
|---|---|
| `API/HostedConsole` | `Attach(uProcessId, &uId)` and `Detach(uId)` |
| `Forms/ConsoleView` | `uint Attach(uint uProcessId)`, next to `Start()`. It sizes itself from the console, which keeps its size. Its destructor detaches instead of killing |
| `Apps/Cmd` | `cmd /ATTACH <id>`. The title is the name of the application. When the process ends, the title says so and the text stays, until the form is closed |
| `Apps/TaskMan` | The table above, in `Tasks::BringToFront()`. The double click and the menu both call it already |

`cmd` shows the form, not TaskMan, so that it has its own button in the taskbar and stays when TaskMan is closed.

## Limits

- What scrolled off before attaching is gone: the kernel only keeps a history while a console is hosted. The screen as it is now is there.
- A program that draws the whole screen itself, like an editor, shows in the form, but can be larger than the desktop. The form then gets scroll bars, or is cut off:
  check which `ConsoleView` does.
- Alt+F1 goes to the first console. That is the one of the desktop when `Startup` started it, which the message box counts on.
- Any application may attach to any console, as it may end any process.

## Steps

1. Kernel: the two calls, `bAttached`, the two fields, and the SDK header. A test application that attaches and detaches.
2. `HostedConsole`, `ConsoleView` and `cmd /ATTACH`.
3. TaskMan: what "Bring to front" does, and the message boxes.
4. Documentation, and the test below.

## Documentation

`API/SystemCalls.md`, `API/Desktop.md` (HostedConsole and `PROCESSINFO`), `Controls/ConsoleView.md`, the section on consoles in `Forms/Design.md`, and
TaskMan and `cmd` in the guide.

## Testing

In Hyper-V, with a program that waits for input, one that prints all the time, and one with graphics:

- Attach, type, Ctrl+C, close the form, attach again. The program is still there.
- Close TaskMan and `cmd` in both orders, and end the desktop with a console attached.
- The program exits while attached, and while the form is being opened.
- Two instances of TaskMan attach to the same console at once.
- `Switch <id>` in the shell while the console is attached.
