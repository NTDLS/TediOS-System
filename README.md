# TightOS

TightOS, is a 64bit hybrid GUI/console-based operating system that is so simple that you can literally read the kernel source-code, in its entirety, inside of a few hours.

🔥 I've been asksed, so lets get this out of the way: NO! This is NOT a Linux fork. TightOS was developed from the ground up and every decision was intentional - as in no API or feature is a work-around of some Windows or Linux quirk.

### Highlights 😎
- TightOS has been tested on most HyperVisors and includes support for all their native hardware, and has been tested on a very limited set of bare-metal.
- It come bundled with a C/C++ compiler, a robust development IDE (we call Visual Dev), full API documentation in `C:\Documentation`.
- Includes a full HTTP MCP for building, debugging, and much more with your favorite LLM. TightOS loves Qwen 4!
- Comes bundled with a port of Git, SSH and SCP.
- Supports standard Remote Desktop protocol, just run `RdpServ password` to set the RDP password then connect with a tool like MSTSC.exe.
  - Even supports connecting drives and clipboard!

__TightOS building itself, yeah - it can do that__

<img width="1020" height="764" alt="image" src="https://github.com/user-attachments/assets/7f1710be-fbc9-4d40-9c59-f63c1475bd45" />

(more screenshots below)

## History Lesson 📜
Originally named TediOS (pronounced tedious, because it was a pain in the a$$ to write taking me over 26 years), it was designed to reverse SHA1 hashes on bare metal instead of dealing with OS overhead, turns out that Microsoft's pre-emptive scheduling was better than I had anticipated. ¯\\(ツ)/¯

__It now serves as:__
- An excellent academic study from bootloader-to-desktop implementation.
- One hell of a good base for a secure OS since there are literally zero dependencies to worry about.
- A good base for embedded systems for IoT devices.
- It’s just stupidly lightweight, only requiring 4MB of RAM and boots to the console in less than 1 second (that’s a use-case, right?)
- Just good fun for those of us with a proper fixation.

## Building 🔨
Want to compile it yourself? Just grab the [Compilers and Linkers](https://networkdls.com/File/Entity/tightos-system/tosbuildtools.7z) and extract them to `C:\tOSBuildTools`, then all of the build scripts will work.

## Apps and Making Changes 😎
We used Qwen to generate a ton of documentation for anyone that wants to make changes, write apps, or just peruse the API. So be sure to check out the [documentation](https://github.com/NTDLS/TightOS/tree/main/Documentation).

## A note about the releases
The full release notes are available at [NetworkDLS.com](https://networkdls.com/Entity/tightos-system/Releases) and I want to be forthcoming: I started on this project when I was 17 years old. I did not keep release notes, I did not know what MM.mm.pp version numbers meant. The whole project went in a hundred different directions; the version jumped to v55 back down to v1 (now under 0). The point being: I had to use some of the zipped archives of the project that I kept over the years to reconstruct the changelog, so it may appear wonky in places.

😧 Some of the archives are available from 2002-2008 at [vkernel.zip](https://networkdls.com/File/Entity/tightos-system/vkernel.zip) and [xkernel.zip](https://networkdls.com/File/Entity/tightos-system/xkernel.zip).

## Screenshots

### Console
<img width="642" height="401" alt="Screenshot 2026-12-19 020523" src="https://github.com/user-attachments/assets/8f2a8aba-5abf-45a6-9573-bb4bdec8f2fb" />

### Video Test
<img width="1017" height="761" alt="Screenshot 2026-12-19 020605" src="https://github.com/user-attachments/assets/4377dae5-316a-4740-b1a5-c20fd11dc04f" />

### Picture Viewer
<img width="1023" height="767" alt="image" src="https://github.com/user-attachments/assets/48682be8-b127-4167-897d-8189891384a0" />

### Disk Manager
<img width="638" height="399" alt="Screenshot 2026-12-19 020052" src="https://github.com/user-attachments/assets/c35ed2b4-279f-4bcb-ac9a-01121b58d293" />

### Console File Manager
<img width="1019" height="768" alt="Screenshot 2026-12-19 020912" src="https://github.com/user-attachments/assets/1ec4c866-a964-457b-8a4c-52574b23ee70" />
