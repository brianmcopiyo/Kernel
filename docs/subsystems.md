## 6. Filesystem and storage

### 6.1 Block devices

AHCI DMA reads and writes 512-byte sectors. Registered disks appear as `sd*` devices, named from the AHCI port number. Up to 16 block devices may be registered. The canonical 64-bit path also keeps a structured request queue with `uint64_t` LBA addressing, dirty-block tracking, and flush/sync counters exposed by `blk`. Narrow width images keep their own bounded scratch or sector models instead of that queue.

| Command | Behavior |
| --- | --- |
| `disks` | Lists active AHCI ports and registered block devices |
| `readtest` | Reads sector 0 of the first block device and prints its first 16 bytes in hexadecimal |
| `blk` | Submits a write through the 64-bit block queue, processes pending requests, reports depth, dirty, read/write/flush/error counters, and syncs dirty blocks |
| `rfs` | Reports RFS1 mount state, entry usage, cwd, and a dirty-block flush result on the canonical and default images |
| `pci` | Lists enumerated PCI devices |

### 6.2 RFS1 layout

The filesystem uses magic `RFS1` (`0x52465331`).

| Item | Value |
| --- | --- |
| Superblock location | LBA 1 |
| Maximum entries | 32 |
| Entry kinds | File or directory, each with a parent directory |
| Starting directory | Root |
| File data start | LBA 8 |
| Maximum name length | 31 characters |
| Path length | Up to 127 characters |
| Maximum file size | 4096 bytes |
| Path forms | Absolute or relative, including `.` and `..` |

Each directory change and metadata update persists through the superblock.

### 6.3 Directories and navigation

| Command | Behavior |
| --- | --- |
| `mkdir <path>` | Creates an empty folder under the resolved parent |
| `rmdir <path>` | Removes an empty directory that is not the current working directory |
| `rmdir -r <path>` | Deletes a directory together with its files and nested directories |
| `cd <path>` | Changes the current directory |
| `pwd` | Prints the current directory path |
| `ls` | Lists the current directory and marks folders with a trailing slash |
| `df` | Reports used entries, allocated file sectors, and stored file bytes |

### 6.4 Files

| Command | Behavior |
| --- | --- |
| `write <filename> <text>` | Creates or replaces a file, or writes piped input when no text is given |
| `append <filename> <text>` | Rebuilds a file with its previous contents plus the new bytes and reallocates sectors when needed |
| `truncate <filename> <size>` | Keeps the leading bytes of a file, or extends it with zero bytes, then rewrites the file |
| `cat <filename>` | Prints file contents, or prints piped input when no filename is given |
| `stat <filename>` | Prints name, size, starting sector, type, and compression state |
| `cp <src> <dst>` | Copies a file, duplicating stored bytes and preserving the compression flag |
| `rm <name>` | Deletes a file |
| `rm -r <name>` | Removes a directory tree |

An appended or truncated file cannot exceed 4096 bytes.

### 6.5 Rename and move

`mv <old> <new>` renames an entry or moves it into another directory.

- Rename updates an entry name.
- A move also updates the parent directory.
- If the destination path names an existing directory, the entry is placed inside that directory under its current name.
- A destination name that already exists in the target directory is rejected.
- A directory cannot be moved into itself or into one of its descendants.
- Moving a directory keeps its descendants attached and refreshes their parent links.
- These updates persist through the superblock.

### 6.6 Compression

`compress <src> <dst>` writes a compressed copy of a file. Compression stores a lossless run-length encoding and marks the destination compressed.

`decompress <src> <dst>` restores the original bytes into an uncompressed file.

---

## 7. Networking

The network stack initializes an Intel e1000 or e1000e adapter found on PCI class `2/0`. When the NIC is ready, the guest uses:

| Setting | Value |
| --- | --- |
| Address | `10.0.2.15` |
| Mask | `255.255.255.0` |
| Gateway | `10.0.2.2` |
| MAC address | Read from the NIC |

The stack supports Ethernet frames, ARP resolution with an 8-entry cache, IPv4, ICMP echo, UDP send, and a TCP client used for HTTP GET.

`net` prints the MAC address and IPv4 address, pings the gateway, and sends a UDP probe. A successful run reports `ping=ok` and `udp=sent`. If the network is unavailable, the command reports that state and returns failure.

---

## 8. Application store

The store downloads packages from an HTTP catalog server. By default it contacts `10.0.2.2` on port `8080`. `STORE_HOST` and `STORE_PORT` change that destination.

Launch the interactive store app with `store` or `app store`. The session uses the prompt `store> `. Inside that session, `list`, `check`, `install <app>`, `update [app]`, `uninstall <app>`, `apply`, `policy`, `acl`, `policy unsigned|restrict|signed on|off`, and `exec <app> <read|write|append|stat|rm> <path> [data]` run directly. `exit` or `quit` returns to the main `> ` prompt. From the main prompt, `store <subcommand>` still runs the same operations.

Store status and policy labels are amber. Package names, versions, paths, and data are green. Captured pipeline and redirection output stays free of ANSI escape sequences. Displayed pipeline results are also emitted without ANSI escape sequences.

Package registry persistence and staged kernel updates live in the modular store layout under `core/store/`, with `core/store.c` keeping the public store API. Installed packages are recorded in `/packages.db` and `/apps/registry.db`. Registry writes use one record per line, reject malformed names, versions, signature flags, and app paths on load, and verify the stored bytes after each write. A spinlock protects the package and registry tables. Each package payload is written as `/pkg.<name>`, and each installed app also lives in its own `/apps/<name>/` directory with `manifest.cfg` and `app.bin`. The catalog holds up to 8 packages, names may be up to 19 characters, and payloads may be up to 2048 bytes.

`app <name>` launches a registered app from `/apps/<name>/manifest.cfg`. If the manifest has no `exec=` command, the launch reports the app directory. Uninstalling an app removes `/apps/<name>/`, `/pkg.<name>`, and the matching registry entries.

The sample server in `tools/app_server.py` publishes:

| Package | Version | Signature |
| --- | --- | --- |
| `hello` | 1 by default, or `--hello-version` | Unsigned |
| `clock` | 1 | Signed |
| `notes` | 2 | Signed |
| `system` | 1 by default, or `/tmp/store-system-version` | Signed |
| `store` | 1 by default, or `/tmp/store-app-version` | Signed |

The running system is a built-in package named `system`. Its current version is compiled as `1`. `store list` always shows that entry as installed, with the compiled version as the local version. When the catalog offers a higher system version, the listing also shows the available version. The sample server publishes `system` as a signed 64-bit x86_64 ELF image.

The store app is also an installed package named `store`, with compiled version `1` until a higher catalog version is installed. `list` shows `store` as installed. `check` compares `system`, `store`, and other installed packages with the catalog. `update store` downloads a higher `store` version, writes the payload to `/pkg.store` and `/apps/store/app.bin`, and records the installed version in `/packages.db` and `/apps/registry.db`.

Signed packages carry an FNV-style signature over the name, version, and payload. Unsigned packages install while unsigned installs are allowed, which is the default. System updates always require a signed package and a valid signature.

| Command | Behavior |
| --- | --- |
| `store` | Starts the interactive store session with the `store> ` prompt |
| `app store` | Starts the same interactive store session |
| `store list` | Fetches `/catalog` and prints name, version, signature state, and local install state, including the built-in `system` package and the `store` package |
| `store check` | Reports whether `system` and `store` are current or a higher version is available, and lists installed packages with newer catalog versions |
| `store install <app>` | Downloads `/package/<app>` and installs it when it is not already present |
| `store update <app>` | Replaces an installed package when the catalog version is newer |
| `store update system` | Stages a higher signed system ELF for the next reboot |
| `store apply` | Places the staged system ELF at `/boot/kernel.elf` for the Limine boot path |
| `store update` | Updates every installed package and stages a higher system version when one is offered |
| `store uninstall <app>` | Deletes the package file and updates the registry |
| `store unsigned` | Reports whether unsigned packages are allowed |
| `store unsigned on` | Allows unsigned packages |
| `store unsigned off` | Blocks unsigned packages |
| `store policy` | Shows unsigned policy, signed protected-path policy, and the protected path list |
| `store acl` | Shows the same policy and protected path list as `store policy` |
| `store policy unsigned on\|off` | Allows or blocks unsigned package installs |
| `store policy restrict on\|off` | Enforces or relaxes unsigned protected-path reads |
| `store policy signed on\|off` | Permits or blocks signed packages from protected paths named in `allow=` |
| `store exec <app> <op> <path>` | Runs a file operation as an installed app under the path policy, including `read`, `write`, `append`, `stat`, and `rm` |

Package names may contain letters, digits, `_`, and `-`.

### 8.1 Protected paths

The store normalizes package and app paths before access checks. Normalization resolves `.` and `..`, collapses duplicate slashes, treats backslashes as separators, and compares names without regard to letter case. A path is protected when it matches one of these entries or lies under a protected prefix:

| Path | Scope |
| --- | --- |
| `/sys` | The directory and every path under it |
| `/boot` | The directory and every path under it |
| `/etc` | The directory and every path under it |
| `/kernel` | The directory and every path under it |
| `/aliases.cfg` | The shell alias file |
| `/packages.db` | The installed-package registry |
| `/store` | The directory and every path under it |
| `/store/registry.db` | The store registry path |
| `/apps/registry.db` | The application registry |
| `/etc/users.db` | The user account database |
| `/etc/perms.db` | The file permission database |

Unsigned packages cannot write, overwrite, rename, truncate, copy onto, or delete protected paths. Unsigned reads of protected paths are denied while the unsigned path restriction is enforced, which is the default. `store policy restrict off` allows unsigned apps to read protected paths, and protected writes remain blocked.

Signed packages can access a protected path only when `store policy signed on` is set and the package manifest lists that path, or a parent of it, in `allow=`. Signed access stays blocked by default.

Install and update inspect the manifest `path=`, `files=`, archive entries, and path tokens in the payload before writing files. A package that targets a protected path without permission is rejected with `Package targets a protected path.` and leaves the previous install state unchanged. App file operations through `store exec` run in the restricted caller context and report `Protected path rejected.` when a check fails.

`store exec` operations are `read`, `write`, `append`, `stat`, `rm`, `truncate`, `remove`, `rename`, `copy`, `mkdir`, and `rmdir`. `stat` uses the protected-path read policy, and `rm` uses the protected-path write policy.

Package uninstall applies the same normalized checks before deleting files the package owns. A protected path is removed only when the package is allowed to modify it. Unauthorized protected files stay in place, and the package record is still removed.

Shell commands typed by the console operator can still manage protected files.

### 8.2 System updates

`store check` compares the compiled system version with the catalog version. It reports `status=current` when no higher version is offered, and `status=available` when the server version is higher. Installed packages with a newer catalog version are listed the same way.

`store update system` downloads `/package/system`, verifies the signature, and accepts only a 64-bit little-endian x86_64 ELF payload. When the offered version is higher than the running version, the ELF is staged at `/store/staging/kernel.elf` on the RFS1 volume. Pending reboot state is recorded in `/store/system.next`. The live kernel image and memory stay unchanged while the update is staged.

The staged ELF is also written to `/boot/kernel.elf` on RFS1. Placement succeeds only when the staged image and the boot image have the same length and bytes, and when `/store/system.next` records `/store/staging/kernel.elf`, `/boot/kernel.elf`, and `boot():/boot/kernel.elf`. Before rebooting, place that verified file on the Limine boot medium at `boot():/boot/kernel.elf`, which is the path Limine loads. `store apply` repeats that placement from the staged ELF, verifies the copies again, and reports both the RFS1 boot path and the Limine destination.

`store update` also stages a higher system version and then updates installed packages. `store install system` is rejected because the system package is built in. `store uninstall system` is rejected so the core system cannot be uninstalled.

After staging, `store list` shows `pending=<version>` for `system`, and `store check` prints the pending version, staging path, and `/boot/kernel.elf`.

---

## 8.1 User accounts and file permissions

Account persistence, permission persistence, and authentication commands live in the modular authentication layout under `core/auth/`, with `core/auth.c` keeping the public authentication API. On startup the kernel creates built-in accounts `root` (UID `0`, admin privilege) and `user` (UID `1000`, standard privilege). Account records are stored in `/etc/users.db`, and the active session starts as `root`. User records must contain a valid name, a numeric UID, and the role `admin` or `user`. Permission records must contain an absolute path, a valid owner name, and a two-character mode of `r` or `-` followed by `w` or `-`. Invalid records are skipped on load, built-in accounts are restored, and saved databases are read back to confirm the written bytes. A failed read-back is written again before the save is treated as complete. Account, permission, package, and application registry files also store a checksum trailer, and a mismatched checksum causes the load to skip the damaged records. Staged system images are read back before `/boot/kernel.elf` and `/store/system.next` are accepted, and the pending state records a checksum of the staged image that `store update system` and `store apply` both verify. `install system` and `uninstall system` stay rejected. Standard users cannot read or write the account, permission, package, registry, staging, or boot database paths, and they cannot change modes on `/apps/` paths. The active user remains in effect after `su` inside the `store>` session and after `exit` or `quit`. A spinlock protects the user and permission tables.

| Command | Description |
| --- | --- |
| `whoami` | Print the active user name |
| `id` | Print the active UID, user name, and role |
| `user list` | List active accounts |
| `user add <name> [role]` | Add an account; `role` may be `admin` or `user`. Restricted to admin privilege |
| `user del <name>` | Remove an account. Restricted to admin privilege. `root` and the active user cannot be removed |
| `su <name>` | Switch the active user session |
| `chown <user> <path>` | Set the owner recorded in `/etc/perms.db`. Restricted to admin privilege |
| `chmod <rw\|ro\|rwx\|r-x\|none> <path>` | Set read and write bits recorded in `/etc/perms.db` |

File ownership and mode bits in `/etc/perms.db` are checked together with path normalization and the protected prefixes `/sys`, `/boot`, `/etc`, `/kernel`, `/aliases.cfg`, `/packages.db`, `/store`, `/store/registry.db`, `/apps/registry.db`, `/etc/users.db`, `/etc/perms.db`, `/boot/kernel.elf`, `/store/staging/kernel.elf`, `/store/system.next`, and `/store/staging`. Paths that contain control characters are rejected. `root` may read and write files subject to those protected-path and policy rules. Non-root users cannot modify protected files, database files, staged boot images, or unowned files that lack write permission. Standard users also cannot read account, permission, package, or application registry databases, and they cannot change modes under `/apps/`. Switching users inside the store session keeps that user active after `exit` or `quit`. Newly created files are owned by the active user. `store exec` applies the same ownership checks. A spinlock serializes shell command execution and protects RFS1 directory state during concurrent access. Status labels are amber and user names, UIDs, roles, paths, and data are green; piped and redirected output stays free of ANSI sequences. Processor, memory, and GPU status labels use the same amber role, while names, IDs, addresses, sizes, resolutions, and values use green. `su` works from `>` and from the `store>` session. Package install, update, uninstall, apply, and policy changes require admin privilege.

