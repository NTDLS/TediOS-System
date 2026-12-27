# McpServ: a language model works on TediOS

`mcpserv` lets a language model like Claude debug TediOS and develop applications for it, over the network. It is a server for the
[Model Context Protocol](https://modelcontextprotocol.io), directly in TediOS: nothing else has to run on the PC. It is a console application, and does not need the desktop.

**There is no password and no encryption. Whoever can connect can do everything with the system**, also erase its disks. Only start it on a network that is yours.

## Start it

Type this in the shell. It prints its address:

```bat
start mcpserv
```

Then, on the PC, once. For Claude Code:

```bat
claude mcp add --transport http tedios http://192.168.1.50:8765/mcp
```

Other clients need the same address, and "Streamable HTTP" as the kind of connection.

- **A client asks for the tools when it starts.** If TediOS was not running then, or has another address now, connect again: `/mcp` in Claude Code. [A fixed address](Network.md) helps.
- **It does not start by itself.** To have it always, check *MCP server* in [Startup](Applications.md#startup). That is also needed to have it again after a blue screen or a restart.
- The PC and TediOS can be connected with one cable, without a router. Then both need [a fixed address](Network.md), like 10.0.0.1 and 10.0.0.2.
- `mcpserv` in the console prints each call. Ctrl+C stops it.

## The settings

`AppData\McpServ\Settings.yaml`. They are read at the start.

| Setting | Default | Meaning |
|---|---|---|
| `port` | 8765 | Part of the address |
| `allow` | `0.0.0.0` | Who can connect: everyone, one address like `10.0.0.5`, or a network like `10.0.0.0/24` |
| `restartSeconds` | 10 | After a blue screen, the system restarts by itself after this time, as long as `mcpserv` runs. 0 for never |
| `log` | `true` | Print each call |

## The tools

The server tells the model what each one does and which parameters it has. A model that has never heard of TediOS also gets a short introduction, which points to `C:\Documentation`.

**The system and processes**

| Tool | What it does |
|---|---|
| `system_info` | Version, uptime, CPU, memory, disks, network, screen, drivers, crashes |
| `list_processes`, `list_threads`, `list_connections` | What runs, what each thread waits for with its call stack, and what is connected |
| `run_command` | A command of the shell, with its text and its exit code. It is terminated when it takes too long |
| `start_application`, `kill_process` | Starts one without waiting for it, and terminates one |
| `console_start`, `console_type`, `console_read` | A console that stays open, for what is interactive |
| `power` | Restarts, shuts down, or makes a blue screen as a test |

**Files**

| Tool | What it does |
|---|---|
| `list_files`, `search_files` | What is in a directory, and text in files |
| `read_file`, `write_file`, `edit_file` | Text files. `edit_file` replaces a piece of one |

**The kernel and the hardware**

| Tool | What it does |
|---|---|
| `read_kernel_log` | The [log](../Kernel/Diagnostics.md#the-log), also that from before the last restart |
| `list_crashes` | Processes that crashed, with the functions that they were in |
| `find_symbols` | Functions and variables of the kernel or a process, by a part of the name |
| `read_memory`, `write_memory` | Of the kernel, a process or a device |
| `list_pci_devices`, `read_hardware`, `write_hardware` | Devices, I/O ports, PCI registers, MSRs |

**The desktop**

| Tool | What it does |
|---|---|
| `list_forms`, `read_form` | All forms, and what is on one [as text](../Forms/FormDescription.md) |
| `screenshot` | The screen, a form or an area. In text mode, the text |
| `click`, `drag`, `move_mouse` | The mouse. `click` also finds a control by its text |
| `type_text`, `press_keys` | The keyboard |
| `form_action` | Brings a form to the front, or closes it |
| `wait_for` | Until a form, a text or a line in the log is there, or a process has ended |
| `clipboard` | Reads or sets its text |

The keyboard also works without the desktop. The mouse, the keys and the screen can be used at the same time, and with [Remote Desktop](Applications.md#rdpserv).

**The debugger**, the same as in [Visual Dev](VisualDev.md#debugging):

| Tool | What it does |
|---|---|
| `debug_start`, `debug_end` | Starts an application, or attaches to a process |
| `debug_breakpoints` | On lines, functions and addresses |
| `debug_continue`, `debug_break` | Runs, makes a step, or stops it |
| `debug_state`, `debug_evaluate` | Where it is, with all variables, and the value of an expression. It can also change one |

It debugs one process at a time. For lines and variables, compile with `-g`. Without that, there are still functions and call stacks.

## Files without the tools

The same server has all files at `/files/`, for large ones and those that are not text:

```bat
curl http://192.168.1.50:8765/files/C:/Apps/Notepad.bxe -o Notepad.bxe
curl -T Notepad.bxe http://192.168.1.50:8765/files/C:/Apps/Notepad.bxe
```

A path of a directory gives what is in it. So a new application from the PC is in TediOS with one command.

## When something goes wrong

- **A tool crashes the server**: a second process does the work, and the first one starts it again after a second. The client can go on. Consoles and the debugger start from the beginning.
- **The kernel crashes**: the system restarts after `restartSeconds`. With *MCP server* in Startup, the client can go on, and `read_kernel_log` with `log` = `previous` says why.
- **A new version of `mcpserv` itself**: copy it to `C:\Apps`, and terminate the server with `kill_process`. It starts again from the new file.
- **Output is missing** from a command that was terminated: an application keeps `printf()` for a moment when it writes to a pipe. Use `console_start` for one that does not end.

## In the source

`Source\Apps\McpServ`:

| File | What is in it |
|---|---|
| `Entry` | The settings, and the process that starts the server again |
| `McpServer` | The protocol, on [HttpServer](../Libraries/Http.md), and `/files/` |
| `ToolCall.h` | What a tool is, its parameters and its answer |
| `SystemTools`, `FileTools`, `KernelTools`, `FormTools`, `DebugTools` | The tools. Each file ends with a list of them |
| `Launcher` | Starts applications, and has the consoles |
| `Symbols` | Names for addresses |
| `DebugSession` | The one process that is debugged, with the library [Debugger](../Libraries/Debugger.md) |
| `Keys` | The names of the keys |

**A new tool** is a function with a line in the `gTools` of its file, and a list of parameters. The model only knows what the description says. So say what it does, when to use it
instead of another one, and what the defaults are, in one or two sentences.
