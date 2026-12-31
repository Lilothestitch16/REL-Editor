# REL Editor 1.2

A Windows program for viewing and editing Wii `.rel` modules (REL version 3), such as the ones used by Super Smash Bros. Brawl.

It shows a module's code, data, text, classes and links, lets you change them, and saves a working `.rel`.

## What's in this folder

| Item | What it is |
|---|---|
| `REL Editor.exe` | The program (64-bit Windows). Nothing to install |
| `source/` | The full source code |
| `README.md` | This file |

## Quick start

1. Run `REL Editor.exe`. Windows may show a SmartScreen warning because the program isn't signed.
2. Choose **File > Open** for one module, or **File > Open folder** for a whole `module` folder. You can also drag a file or folder onto the window.
3. Pick a tab, select a row and press **Edit...** (or double-click the row).
4. Press **F5** to check the module, then **Ctrl+S** to save.

The first time you save over a file, the original is kept next to it as `.bak`.

Opening the whole folder is better than opening one file: the editor can then name functions in other modules and follow links into them.

## Offsets

Locations are written as **section+offset**, with the offset in hex.

| Written as | Means |
|---|---|
| `1+0x5718` | Section 1 of this module, offset 5718 |
| `27:1+0x120` | Module 27, section 1, offset 120 |
| `main:0x80012345` | An address in the main program (`main.dol`) |

To jump to an offset, open the **Code** or **Data** tab, choose the section, and type the offset in **Go to** (Ctrl+G). These are offsets inside a section, not positions in the file. The status bar shows both.

## Tabs

| Tab | What it shows | What you can do |
|---|---|---|
| Overview | Module ID, sizes, start and exit functions | Change the ID and the start, exit and unresolved functions |
| Sections | Every section in the module | Add space, export, import |
| Map | What each part of a section is | Find uses, export the map |
| Code | PowerPC instructions, by function | Edit instructions and their links |
| Data | Values in the data sections | Edit numbers, hex and pointers |
| Links | Every relocation | Add, edit, delete, follow |
| Strings | Text in the module | Edit text, up to the space available |
| Classes | C++ classes and their vtables | Show the vtable, find uses |
| Hex | Raw bytes | Type over bytes or text |

Function and class names are worked out from the module itself, so some are generic, such as `sub_5154`.

## Common edits

### Change a number
On the **Data** tab, go to the offset and press **Edit...**. Choose the type (`Number (float)`, `Whole number`, `Hex` or `Pointer`) and enter the value.

### Change an instruction
On the **Code** tab, go to the offset, press **Edit...** and type the new instruction. Branch targets are section offsets:

```
b 0x7868
bne 0x5770
lfs f0, 0x10(r31)
rlwinm. r0, r0, 0, 26, 26
nop
.long 0x60000000
```

If an instruction has a **link**, the game overwrites its address part when the module loads. Change the link target, not the number in the instruction.

### Add new code or data
1. On the **Sections** tab, select the section and press **Add space...**. The editor tells you where the new space starts.
2. Put your code or values there.
3. Change an existing instruction to `b` to your new code, and end the new code with a `b` back.

Everything already in the module keeps its section offset, so existing links still work.

### Load an address with a link
An address needs two linked instructions: one for the high half and one for the low half.

```
lis r3, 0        Link: High half (ADDR16_HA)   Target: 5+0x2AE0
lfs f0, 0(r3)    Link: Low half (ADDR16_LO)    Target: 5+0x2AE0
```

If you add these on the **Links** tab instead, the location is the instruction's offset **plus 2**. On the Code tab the editor does that for you.

## Shortcuts

| Keys | Action |
|---|---|
| Ctrl+O / Ctrl+Shift+O | Open a file / a folder |
| Ctrl+S / Ctrl+Shift+S | Save / Save as |
| Ctrl+Z / Ctrl+Y | Undo / Redo |
| Ctrl+F / F3 | Find / Find next |
| Ctrl+G | Go to offset |
| Alt+Left / Alt+Right | Back / Forward |
| Ctrl+C | Copy the selected rows |
| F5 | Check module |

In the Hex tab, search for bytes (`3F 80 00 00`) or text in quotes (`"Mario"`).

## Problems

**"Can't be opened because it is blank"**
Every byte in that file is zero, so there is nothing to read. Extract the module again from your game disc. **File > Repair blank files...** can also replace blank files using a folder of good copies. It only uses copies with the same name and size, and keeps the old files as `.bad`.

**My edit doesn't show up in the game**
- Check that the file is named exactly right, for example `st_battle.rel` and not `st_battle (1).rel`.
- Close Dolphin completely and don't load a save state. A save state can bring back the old module.
- Check that you replaced the file in the folder the game really loads from.

**The game freezes after an edit**
Put the `.bak` file back, then redo the edits one at a time. **Check module** finds broken file structure. It can't tell whether your new code is correct.

**Limits**
- Only REL version 3 is supported.
- `main.dol` can't be opened. Links into it are shown by address, with a name for some of them.
- Text editing is limited to plain English letters, digits and symbols.

## Building from source

You need [mingw-w64](https://www.mingw-w64.org/). On Debian or Ubuntu:

```sh
sudo apt install g++-mingw-w64-x86-64
cd source
sh build.sh
```

This creates `REL Editor.exe` in the `source` folder. The program is statically linked and uses no other libraries.

### Source files

| File | What it does |
|---|---|
| `gui.cpp` | The Windows interface |
| `rel.hpp` | Reads, analyses, edits, checks and rebuilds modules |
| `ppc.hpp` | PowerPC assembler and disassembler, including Wii paired singles |
| `map.hpp` | Works out what each part of a section is, and names it |
| `maptool.cpp` | Command-line tool that exports maps and disassembly for many modules |
| `test.cpp` | Command-line test of the engine |
| `app.rc`, `app.ico`, `app.manifest` | Icon, version details and Windows settings |
| `build.sh` | Builds the program |

`rel.hpp` and `ppc.hpp` don't depend on Windows, so you can use them in your own tools:

```cpp
#include "rel.hpp"
#include <cstdio>
#include <fstream>
#include <iterator>

int main() {
    std::ifstream f("st_battle.rel", std::ios::binary);
    Bytes data((std::istreambuf_iterator<char>(f)), {});
    Rel rel;
    std::string error = rel.parse(data);
    if (!error.empty()) { puts(error.c_str()); return 1; }

    // Replace the instruction at 1+0x120 with nop
    u32 word;
    if (!ppc::assemble("nop", 0x120, word, error)) { puts(error.c_str()); return 1; }
    wr32(&rel.img[rel.sections()[1].off + 0x120], word);

    Bytes out = rel.build();
    std::ofstream("st_battle_new.rel", std::ios::binary).write((char*)out.data(), out.size());
}
```

### Test and map tool (Linux)

```sh
g++ -std=c++17 -O1 -o test test.cpp
./test /path/to/module/*.rel

g++ -std=c++17 -O1 -o maptool maptool.cpp
mkdir -p "out/Section maps" "out/Disassembly"
./maptool out /path/to/module/*.rel
```

The test rebuilds every module and checks that the result matches the original byte for byte. It also disassembles and reassembles every instruction, and tries adding space and links. It writes two working files, `all.s` and `all.txt`, to the current folder.

On a set of 126 intact Brawl modules, all 126 rebuilt exactly and all 2,915,871 instruction words were recognised and reassembled correctly.

## Game files

No game files are included. Use modules from your own copy of the game.
