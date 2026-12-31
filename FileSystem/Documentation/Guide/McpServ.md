# McpServ: a language model works on TightOS

`mcpserv` lets a language model debug TightOS and develop applications for it, over the network. It is a server for the
[Model Context Protocol](https://modelcontextprotocol.io), directly in TightOS: nothing else has to run on the PC. It is a console application, and does not need the desktop.

What goes wrong most often, and how to make a test machine with the server on: [Tips for a language model](McpTips.md).

**There is no password and no encryption. Whoever can connect can do everything with the system**, also erase its disks. Only start it on a network that is yours.

## Start it

Type this in the shell. It prints its address:

```bat
start mcpserv
```

Then, on the PC, once.

```bat
mcp add --transport http tightos http://192.168.1.50:8765/mcp
```

Other clients need the same address, and "Streamable HTTP" as the kind of connection.

- **A client asks for the tools when it starts.** If TightOS was not running then, or has another address now, connect again: `/mcp` [A fixed address](Network.md) helps.
- **It does not start by itself.** To have it always, check *MCP server* in [Startup](Applications.md#startup). That is also needed to have it again after a blue screen or a restart.
- The PC and TightOS can be connected with one cable, without a router. Then both need [a fixed address](Network.md), like 10.0.0.1 and 10.0.0.2.
- `mcpserv` in the console prints each call. Ctrl+C stops it.

## The settings

`Services\McpServ.bxe.yaml`. They are read at the start.

| Setting | Default | Meaning |
|---|---|---|
| `port` | 8765 | Part of the address |
| `allow` | `0.0.0.0` | Who can connect: everyone, one address like `10.0.0.5`, or a network like `10.0.0.0/24` |
| `restartSeconds` | 10 | After a blue screen, the system restarts by itself after this time, as long as `mcpserv` runs. 0 for never |
| `log` | `true` | Print each call |

## The tools

The server tells the model what each one does and which parameters it has. A model that has never heard of TightOS also gets a short introduction, which points to `C:\Documentation` and to [the tips](McpTips.md).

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
| `list_files` | What is in a directory |
| `search_files` | Text in files, also with [regular expressions](../Libraries/Text.md#regex), whole words, the lines around it, or only which files have it |
| `read_file` | One text file or several |
| `write_file` | A whole text file. It keeps the kind of line ends, and refuses when the file has changed since the model has read it |
| `edit_file`, `edit_files` | Replaces pieces. `edit_files` does it in several files, all or none |

`list_files` and `search_files` leave out what nobody wrote: directories named `.git`, `.vs`, `.cache`, `Obj`, `Bin` and `node_modules`. The answer says so, and `all_directories` has them too.

An edit names the old text. When it is not in the file exactly, but one place has it with another indentation, that one is taken and the new text is indented like it. Otherwise the answer has the most similar place
with its line numbers, and nothing is changed.

**Source code**

| Tool | What it does |
|---|---|
| `outline_file` | The classes and functions of a file in C, C++, C# or Java, the labels of assembly and batch files, or the headings of a `.md` file, with their lines |
| `read_section` | One of them by its name, like `MainForm::OnHello`, with the comment before it |
| `find_definition` | Where a name is defined and declared, also in the headers of the SDK |
| `find_references` | Every line that uses it. Others with the same name, comments and texts are not in it |
| `list_symbols` | Classes, functions, variables and macros by a part of the name |
| `check_file` | The errors and warnings of a file, a directory or a project, without a build |

The first two only look at the text, so they work with any file, and without the compiler. The other four ask [clangd](../Libraries/Clangd.md), for C and C++. It takes the settings from the `.vdproj` file in the directory
of the file or above it, like those of the applications of TightOS, or from a `compile_flags.txt`: that is how the libraries and the kernel of TightOS have it. The first question about a project can take some seconds. `clangd` ends when nobody has asked for 10 minutes.
What [a form](Forms.md) or [`Resources.yaml`](Resources.md) makes has to be there, or `check_file` says that it is missing: `vdbuild` makes it.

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

It debugs one process at a time. For lines and variables, compile with `-g`, and use the [Debug build](Building.md#release-and-debug) of TightOS for those of its libraries. Without that, there are still functions and call stacks.

## Files without the tools

The same server has all files at `/files/`, for large ones and those that are not text:

```bat
curl http://192.168.1.50:8765/files/C:/Apps/Notepad/Notepad.bxe -o Notepad.bxe
curl -T Notepad.bxe http://192.168.1.50:8765/files/C:/Apps/Notepad/Notepad.bxe
```

A path of a directory gives what is in it. So a new application from the PC is in TightOS with one command.

## When something goes wrong

- **A tool crashes the server**: a second process does the work, and the first one starts it again after a second. The client can go on. Consoles and the debugger start from the beginning.
- **The kernel crashes**: the system restarts after `restartSeconds`. With *MCP server* in Startup, the client can go on, and `read_kernel_log` with `log` = `previous` says why.
- **A new version of `mcpserv` itself**: copy it to `C:\Services`, and terminate the server with `kill_process`. It starts again from the new file.
- **Output is missing** from a command that was terminated: an application keeps `printf()` for a moment when it writes to a pipe. Use `console_start` for one that does not end.

## In the source

`Source\Apps\McpServ`:

| File | What is in it |
|---|---|
| `Entry` | The settings, and the process that starts the server again |
| `McpServer` | The protocol, on [HttpServer](../Libraries/Http.md), and `/files/` |
| `ToolCall.h` | What a tool is, its parameters and its answer |
| `SystemTools`, `FileTools`, `SourceTools`, `SymbolTools`, `KernelTools`, `FormTools`, `DebugTools` | The tools. Each file ends with a list of them |
| `TextFile`, `TextEdit` | A text file with its line ends, what the model knows of it, and replacing a piece |
| `Outline` | What is in a source file, by its text |
| `CodeSession` | The one `clangd`, with the library [CodeTools](../Libraries/CodeTools.md) |
| `Launcher` | Starts applications, and has the consoles |
| `Symbols` | Names for addresses |
| `DebugSession` | The one process that is debugged, with the library [Debugger](../Libraries/Debugger.md) |
| `Keys` | The names of the keys |

**A new tool** is a function with a line in the `gTools` of its file, and a list of parameters. The model only knows what the description says. So say what it does, when to use it
instead of another one, and what the defaults are, in one or two sentences.
