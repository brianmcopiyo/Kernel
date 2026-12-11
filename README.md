# Kernel

A freestanding x86_64 kernel booted by Limine. It initializes the serial console, framebuffer console, memory managers, PCI bus, AHCI storage, and a small RFS1 filesystem, then starts an interactive shell.

## Requirements

- `x86_64-elf-gcc` and `x86_64-elf-ld`, or a host `gcc`/`ld` that can produce freestanding x86_64 objects
- GNU Make
- `xorriso`
- Limine installed so its BIOS and UEFI boot files are available under `LIMINE_DIR` (default `/usr/local/share/limine`)
- `qemu-system-x86_64` for local boot

Compile flags are `-std=gnu11 -ffreestanding -fno-stack-protector -fno-pic -mno-red-zone -mcmodel=kernel -mgeneral-regs-only -Wall -Wextra -Werror`.

## Build

```sh
make clean && make
make iso
```

`make` builds `build/kernel.elf`. `make iso` creates `build/kernel.iso` and installs the Limine BIOS stages.

An equivalent build with the host compiler is:

```sh
make CC=gcc LD=ld clean all
```

## Boot

```sh
make run
```

This starts QEMU with `-M q35`, boots the ISO, and connects COM1 to the terminal. The framebuffer console mirrors serial output, renders ANSI RGB and 256-color sequences, and accepts PS/2 keyboard input. Shift produces uppercase letters and symbols, including `&` for conditional command chains, `|` for pipes, `*` and `?` for wildcards, `>` for output redirection, `"` for double quotes, and `?` is produced with Shift plus `/`. Single quotes and backslash escapes are typed directly. Left and right arrows move the input cursor, Backspace deletes the character before the cursor, and Up and Down arrows navigate command history. Tab completes a unique command name, alias, or current-directory RFS1 entry.

To expose a SATA disk to the AHCI controller, attach a raw image as an IDE/SATA drive, for example:

```sh
qemu-system-x86_64 -M q35 -cdrom build/kernel.iso -drive file=disk.img,if=none,id=hd0,format=raw -device ide-hd,drive=hd0 -serial stdio -no-reboot
```

The kernel scans PCI, initializes the AHCI controller at class `1/6`, registers ATA disks as block devices, and mounts block device 0 when an `RFS1` superblock is present at LBA 1.

## Filesystem and storage

AHCI DMA reads and writes 512-byte sectors. Registered disks appear as `sd*` devices. `disks` lists active AHCI ports and registered block devices. `readtest` reads sector 0 of the first block device and prints its first 16 bytes in hexadecimal.

The filesystem uses magic `RFS1` (`0x52465331`). The superblock occupies LBA 1 and holds up to 32 entries. Each entry is a file or a directory and records its parent directory. The root directory is the starting working directory. File data starts at LBA 8. Names are at most 31 characters, and paths may be absolute or relative, including `.` and `..`. `mkdir` creates an empty folder under the resolved parent. `rmdir` removes an empty directory that is not the current working directory. `rmdir -r` deletes a directory together with its files and nested directories. `cp` copies a file. `df` reports filesystem capacity. `compress` writes a compressed copy, and `decompress` restores the original bytes. File copy duplicates stored bytes and preserves the compression flag. Capacity reporting counts used entries, allocated file sectors, and stored file bytes. Compression stores a lossless run-length encoding of a file and marks it compressed. Decompression restores the original bytes into an uncompressed file. `cd` changes the current directory, and `pwd` prints its path. `ls` lists the current directory and marks folders with a trailing slash. `mv` renames an entry or moves it into another directory. Append rebuilds a file with its previous contents plus the new bytes and reallocates sectors when needed. An appended file cannot exceed 4096 bytes. Truncation keeps the leading bytes of a file, or extends it with zero bytes, then rewrites the file and persists the superblock. A truncated file cannot exceed 4096 bytes. Directory changes and folder updates persist through the superblock. Rename updates an entry name, and a move also updates the parent directory. If the destination path names an existing directory, the entry is placed inside that directory under its current name. A destination name that already exists in the target directory is rejected. A directory cannot be moved into itself or into one of its descendants. These updates persist through the superblock. Moving a directory keeps its descendants attached and refreshes their parent links. A line may chain commands with `;`, which always runs the next command, or with `&&`, which runs the next command only when the previous command returned success. `repeat --count=<1..32> <command>` runs a command multiple times. `find --name=<str> --type=file|dir|all --sort=name|size|none --prefix=<str>` lists matching entries in the current directory, using the same flag style as `ls`. `--name=` keeps entries whose names contain the given substring, `--type=` limits results to files, directories, or both, `--prefix=` keeps names that start with the given text, and `--sort=` orders matches by name or size. `ls --type=file|dir|all --sort=name|size --prefix=<str>` filters and sorts the current directory listing. Command output uses distinct colors: command names are blue, flags and metadata labels are amber, and command data is green. Pipes, `>`, and `>>` capture plain text without color sequences. The shell keeps the latest 16 commands. `history` lists them, and `history run <index>` executes a stored command. Up and Down arrows load history entries into the current input line for editing. `set <NAME> <VALUE>` stores an environment variable, and `env` lists the stored variables. `$VAR` expands to the variable value during line and command execution. An unset variable expands to an empty string. `alias <name>=<command>` or `alias <name> <command>` defines an alias, `alias` lists aliases, and `unalias <name>` removes an alias. Aliases persist in `/aliases.cfg` on the mounted RFS1 volume and are restored at shell startup. `source <script>` runs a script file from the mounted volume, including script names that end in `.sh`, and a command ending in `.sh` also runs as a script. Script lines may use aliases, variables, command chaining, pipes, and wildcard expansion. `>` writes command output to a file on the mounted RFS1 volume, and `>>` appends command output to a file. Redirection works for a single command and for commands inside `;` and `&&` chains. `|` sends captured output from the left-hand command to the right-hand command. A pipeline may contain up to four stages, and redirection may be used on a pipeline stage. `cat` with no filename prints the piped input. `write <filename>` and `append <filename>` with no following text write or append the piped input. `*` matches any sequence of characters and `?` matches one character in current-directory RFS1 entry names. A wildcard token expands to the matching entry names before the command runs. If no entry matches, the original token is kept. Tab completes a unique command name or alias, and completes a unique current-directory file or directory name used as a path argument. Tab also completes the command after a `|`. Double quotes group text and still expand `$VAR`. Single quotes group text and keep `$`, `*`, and `?` literal. A backslash escapes the next character outside single quotes. Quoted spaces stay inside one argument, and quoted `;`, `&&`, `|`, and `>` are treated as ordinary text. `grep [-i] [-n] <pattern> [filename]` prints lines that contain the pattern, reading a file or piped input. `-i` matches without regard to letter case, and `-n` prefixes each matching line with its 1-based line number. `sort [-r] [filename]` prints lines in ASCII order, and `-r` reverses that order. `uniq [-c] [filename]` collapses adjacent duplicate lines, and `-c` prefixes each remaining line with its repeat count. `head [-n <count>] [filename]` prints the first lines, defaulting to 10. `tail [-n <count>] [filename]` prints the last lines, defaulting to 10. `wc [filename]` prints line, word, and byte counts.

Example session:

```text
write hello.txt Hello
append hello.txt world
cat hello.txt
truncate hello.txt 5
stat hello.txt
mkdir docs
cd docs
pwd
write note.txt saved
ls --type=file --sort=name --prefix=n
find --name=note --type=file --sort=name --prefix=n
cd ..
cat docs/note.txt
mv docs/note.txt docs/readme.txt
mv docs/readme.txt docs
cat docs/readme.txt
cp docs/readme.txt docs/copy.txt
compress docs/copy.txt docs/copy.rz
decompress docs/copy.rz docs/copy.out
cat docs/copy.out
df
write hello.txt Hello && cat hello.txt
repeat --count=2 pwd
set GREETING hello
set FILE hello.txt
write $FILE $GREETING
cat $FILE
env
history
history run 1
alias where=pwd
where
alias
source boot.sh
unalias where
pwd > cwd.txt
pwd >> cwd.txt
cat cwd.txt
ls --sort=name > listing.txt ; cat listing.txt
pwd | cat
ls | cat
pwd | write piped.txt
cat piped.txt
write alpha.txt one
write alpine.txt two
write beta.log three
cat a*.txt
cat alpine.tx?
stat alpha.txt
write quote.txt "hello world"
cat quote.txt
write quote.txt 'literal $FILE'
cat quote.txt
write lines.txt alpha
append lines.txt beta
grep alpha lines.txt
grep -i ALPHA lines.txt
grep -n alpha lines.txt
head -n 1 lines.txt
tail -n 1 lines.txt
wc lines.txt
sort lines.txt
sort -r lines.txt
uniq lines.txt
uniq -c lines.txt
cat lines.txt | grep -i BETA
cat lines.txt | sort
cat lines.txt | uniq
cat lines.txt | wc
rm docs/readme.txt
rm docs/copy.txt
rm docs/copy.rz
rm docs/copy.out
rmdir docs
mkdir tree
write tree/leaf.txt data
rm -r tree
ls
rm hello.txt
```

## Shell commands

| Command | Description |
| --- | --- |
| `help` | List available commands |
| `uptime` | Print seconds since the PIT started |
| `ticks` | Print the PIT tick count |
| `meminfo` | Print total and free physical pages |
| `pci` | List enumerated PCI devices |
| `disks` | List AHCI ports and block devices |
| `readtest` | Read sector 0 and print the first 16 bytes |
| `ls [--type=file\|dir\|all] [--sort=name\|size] [--prefix=<str>]` | List the current directory, optionally filtered and sorted |
| `find [--name=<str>] [--type=file\|dir\|all] [--sort=name\|size\|none] [--prefix=<str>]` | Find current-directory entries by name substring, type, prefix, and sort order |
| command colors | Show command names in blue, flags and metadata in amber, and data in green |
| `repeat --count=<1..32> <command>` | Run a command repeatedly |
| `history` | List the latest stored commands, up to 16 entries |
| `history run <index>` | Execute history entry `index` |
| Up / Down | Load previous or next history entries into the input line |
| Left / Right | Move the input cursor |
| Backspace | Delete the character before the cursor |
| Tab | Complete a unique command, alias, or current-directory path |
| `set <NAME> <VALUE>` | Store or replace an environment variable |
| `env` | List environment variables |
| `<command> > <file>` | Write command output to a file |
| `<command> >> <file>` | Append command output to a file |
| `<command> \| <command>` | Send captured output from the left command to the right command |
| `*` and `?` | Expand wildcards against current-directory RFS1 entry names |
| `"..."`, `'...'`, and `\` | Group text, keep quoted operators literal, and escape the next character |
| `grep [-i] [-n] <pattern> [filename]` | Print lines containing a pattern, optionally ignoring case or showing line numbers |
| `sort [-r] [filename]` | Print lines from a file or piped input in ASCII order, or in reverse with `-r` |
| `uniq [-c] [filename]` | Collapse adjacent duplicate lines, optionally prefixing repeat counts |
| `head [-n <count>] [filename]` | Print the first lines of a file or piped input |
| `tail [-n <count>] [filename]` | Print the last lines of a file or piped input |
| `wc [filename]` | Print line, word, and byte counts for a file or piped input |
| `$VAR` | Expand an environment variable during command execution |
| `alias [<name>=<command>]` | List aliases, or define an alias and persist it |
| `unalias <name>` | Remove an alias and update the persisted alias file |
| `source <script>` | Run a script from the mounted RFS1 volume |
| `stat <filename>` | Print name, size, starting sector, type, and compression state |
| `cat <filename>` | Print file contents, or print piped input when no filename is given |
| `write <filename> <text>` | Create or replace a file, or write piped input when no text is given |
| `append <filename> <text>` | Append text to a file, creating it if needed, or append piped input when no text is given |
| `truncate <filename> <size>` | Set a file size, keeping leading bytes or extending with zeros |
| `rm [-r] <name>` | Delete a file, or remove a directory tree with `-r` |
| `<command> ; <command>` | Run commands in sequence |
| `<command> && <command>` | Run the next command only if the previous command succeeded |
| `cp <src> <dst>` | Copy a file |
| `mv <old> <new>` | Rename or move a file or directory |
| `mkdir <path>` | Create a directory |
| `rmdir [-r] <path>` | Remove an empty directory, or remove a directory tree with `-r` |
| `cd <path>` | Change the current directory |
| `pwd` | Print the current directory path |
| `df` | Print entry usage, allocated sectors, and stored file bytes |
| `compress <src> <dst>` | Write a lossless compressed copy of a file |
| `decompress <src> <dst>` | Restore a compressed file into an uncompressed file |
| `clear` | Clear the console |
