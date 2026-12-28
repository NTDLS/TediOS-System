# Tips for a language model on TediOS

What goes wrong most often when a language model works on TediOS, and how to avoid it. [McpServ](McpServ.md) has the tools themselves. The server tells every
model that connects to read this first.

## A test machine that skips Setup

Started from the CD or a USB stick, TediOS displays [Setup](Installing.md#on-a-hard-disk) first, and the MCP server is off. A model can not get past
that by itself: it has no tools until the server runs. By hand it is Down and Enter, *Exit (Run Live)*, and then `start mcpserv` in Cmd.

For tests without anybody at the keyboard, make an image with a `Startup.yaml` of its own. Build as usual first (`BuildEverything.bat`), then, in
`TediOS-System`:

```bat
MD "%TEMP%\TediOSTest\System"
COPY FileSystem\System\Startup.yaml "%TEMP%\TediOSTest\System\"
```

In that copy, set `enabled: false` for the entry `application: install`, and `enabled: true` for `McpServ.bxe`. Then:

```bat
Tools\Bin\ImageBuilder.exe usb "%TEMP%\TediOSTest\test.img" 900 FileSystem ..\TediOS-Compilers\FileSystem ..\TediOS-VisualDev\FileSystem ..\TediOS-Games\FileSystem --over "%TEMP%\TediOSTest"
```

The directories are combined into the disk, and the files after `--over` replace those with the same name. No repository is changed.

`test.img` is a raw disk, for a USB stick or a machine that takes one. Hyper-V wants a VHD: that is the same bytes with the 512-byte footer of a fixed VHD
at the end. This makes one in Python, `python vhd.py test.img test.vhd`:

```python
import os, shutil, struct, sys, time, uuid
shutil.copyfile(sys.argv[1], sys.argv[2])
with open(sys.argv[2], "ab") as disk:
    disk.write(bytes(2 << 20))
    size = disk.tell()
    cylinders = min(size // 512 // (16 * 63), 65535)
    footer = struct.pack(">8sIIQI4sI4sQQHBBI", b"conectix", 2, 0x10000, 0xFFFFFFFFFFFFFFFF, int(time.time()) - 946684800,
        b"ted ", 0x10000, b"Wi2k", size, size, cylinders, 16, 63, 2) + bytes(4) + uuid.uuid4().bytes + bytes(1)
    footer += bytes(512 - len(footer))
    check = ~sum(footer) & 0xFFFFFFFF
    disk.write(footer[:64] + struct.pack(">I", check) + footer[68:])
```

Use a machine that you make for the test, and leave the other machines of the PC alone. Making and starting one needs an administrator.

**The address.** The kernel log on the serial port has a line `Network: DHCP gave ...`. `mcpserv` also prints its address when it starts.

## Files

- `read_file` ends with a line like `[line ends are CRLF]`. It is not part of the file: do not write it back.
- `write_file` makes the directories that are not there. An application that saves does not: a new system has no `C:\Files`, for example.
- What runs keeps its old file. Start an application again after you copy a new one. The kernel, the drivers and the libraries belong together: copy all of
  them, and restart.
- Large or binary files go over HTTP, `curl -T`, see [Files without the tools](McpServ.md#files-without-the-tools).
- A CD can not be written. A USB image can, but what is written there is gone when the image is made again.

## The desktop

- `list_forms` and `read_form` first: they are faster and more exact than `screenshot`. Look again after each step that opens or closes a form.
- `press_keys` with `Win` opens the Task menu. Then `type_text` and `Enter` start an application, run a command line or open a path.
- A menu near the bottom of the screen opens upward. Take a screenshot before you click an item of it by its position.
- `click` with `double` for what opens with a double click.
- Desktop looks at its directories and settings every one or two seconds. Wait a moment after you write one, before you look.
- A form with unsaved changes asks before it closes, and a message box takes the next keys. `list_forms` shows it.
- A command that was started on the desktop runs in a form of Cmd, titled *Finished with code ... - press any key to close* when it is done.
- `run_command` runs on its own console: its forms and output are not on the desktop. Use `start_application` for what has forms.

## When something seems wrong

- `list_crashes`, and `read_kernel_log`. After a blue screen, with `log` = `previous`.
- `list_threads` with stacks, for what hangs.
- The system restarts by itself after a blue screen only while `mcpserv` runs, and the client can only go on when *MCP server* is in
  [Startup](Applications.md#startup).
