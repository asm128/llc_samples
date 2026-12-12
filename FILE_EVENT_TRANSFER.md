# LLC file-event transfer

`llc/llc_file_event.h` defines the transfer protocol used by `llc_file_send` and `llc_ide`.

`llc_file_send -send <file-or-folder> [host] [port]` accepts either one file or a complete directory tree. A folder is represented by idempotent `FILE_EVENT_CreateDirectory` events followed by its nested files; the transmitted destination root is the source folder's name. Empty directories are retained. The receiver writes below its working directory and never accepts absolute paths, drive letters, empty components, `.` or `..` components.

The sender keeps only one 60,000-byte read buffer at a time. Directory metadata is streamed through a recursive iterator without reading file contents or retaining the whole tree; this also supports trees larger than LLC's 65,535-element dynamic-array limit. `fileSendUpdate()` is the transfer state-machine tick: when the LLC connection queue is idle, exactly one directory event or one file-range write is queued. The next tick advances to the next tree entry or unconfirmed range. A write event always contains the destination relative path, byte offset, and bytes, so replaying the event writes the same range again instead of appending it. Range offsets use the wide file-write API and do not wrap at 65,535 bytes.

After every file's write ranges have left the transport queue, the sender enters the query phase. It queues at most one `FILE_EVENT_QueryRangeHash` per update tick. The IDE reads only the requested remote range and replies with its relative path, offset, count, generation, CRC, and read result. The sender confirms a range only when all identifying fields match and the remote CRC equals the locally read CRC. It resends only unconfirmed ranges for up to five generations before advancing to the next file.

Transport delivery is not treated as file-write success. The receiver applies each write independently, and the hash query is the application-level verification step. CRC32 is a transfer check, not cryptographic authentication; the protocol does not truncate a pre-existing destination tail or provide a power-loss durability guarantee.
