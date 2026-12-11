# LLC file-event transfer

`llc/llc_file_event.h` defines the transfer protocol used by `llc_file_send` and `llc_ide`.

The sender keeps only one 60,000-byte read buffer at a time. `fileSendUpdate()` is the transfer state-machine tick: when the LLC connection queue is idle, a write event for exactly one range is read and queued. The next tick advances to the next unconfirmed range. A write event always contains the destination filename, byte offset, and bytes, so replaying the event writes the same range again instead of appending it.

After every write range has left the transport queue, the sender enters the query phase. It queues at most one `FILE_EVENT_QueryRangeHash` per update tick. The IDE reads only the requested remote range and replies with its filename, offset, count, generation, CRC, and read result. The sender confirms a range only when all identifying fields match and the remote CRC equals the locally read CRC. It resends only unconfirmed ranges for up to five generations.

Transport delivery is not treated as file-write success. The receiver applies each write independently, and the hash query is the application-level verification step. CRC32 is a transfer check, not cryptographic authentication; the protocol does not truncate a pre-existing destination tail or provide a power-loss durability guarantee.
