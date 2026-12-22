# MELINA file server

This windowed application runs the LLC UDP server. Its existing `processEvents` pass routes each `SYSTEM_EVENT_File` request to `llc::serverFileEventProcess`; that adapter uses `eventExtractAndHandle` and sends a reply only when `fileEventApply` reports one. `llc::fileEventApply` owns the choice of file operation. The IDE routes file, process, and AI events in one pass over its received queue and uses the same adapter for file replies.

Build `llc_file_server` from `llc_samples.slnx` with `Debug|x64`. The checkout needs the matching LLC event-envelope branch with `llc_file_event_server.h` until that work is merged. `FILE_EVENT` values changed to start at zero; build the sender and receiver against the same LLC revision.

The sender and receiver on these branches use the same typed file-event payload layout. A `WriteRange` contains a fixed header (offset, count, path length), followed by path bytes and content bytes. Range-hash query and result events have fixed headers followed by path bytes. Directory names are raw path bytes. Builds from before this layout change are incompatible with these file events; rebuild both endpoints from the matching LLC and `llc_samples` branches. SSiege supplies the parent/child event dispatch pattern; the file payload layout is defined in LLC's `llc_event_file.h`.

Run from the intended working directory:

```powershell
llc_file_server.exe -serve D:\path\to\receive\root 9867
```

The root must already exist. The application changes its working directory to that root, so relative file-event names resolve there. The optional port defaults to `9867`. The window shows server status and has Stop, Restart, and Exit controls.

The window also shows received file-event totals, successful range writes, distinct file paths seen per source, files created by writes, created-directory events, bytes written, failures, and the last source address and port. The append-only journal is `<absolute-root>.events.tsv`, beside the receive root. Every received event is appended and flushed before application; write and create-directory events get a second `A` (applied) or `F` (failed) row. `R` marks receipt, and `C` marks a successful write to a file that was absent just before the write. Columns are Unix milliseconds, phase, IPv4 address, source port, file event name, range offset, range length, byte count, result, and escaped filename. An extraction failure records `unavailable` in the event name field. No file content is stored. There is no delete event in the current file protocol, so deletes are not reported.

`llc::SFileServerStats` retains per-source totals and successful range-write timestamps in memory. `llc::serverFileRangesWritten` returns the number of distinct file ranges successfully written in a `[beginMs, endMs)` time span. The journal preserves the full event history if the process closes or crashes.

For a sender on the same Windows host, use the IPv4 address of the selected network adapter. In the local test, connecting to `127.0.0.1` failed with “The requested address is not valid in its context”; connecting to the host's active adapter address succeeded. The server must be listening on the chosen port.

In a local Debug x64 test on the stats branch, a 2 MiB tree transfer completed with sender exit 0 at `-ranges-per-tick 1`; the receiver's SHA-256 matched, and both the zero-byte file and empty folder were present. The event journal contained 114 rows. At `-ranges-per-tick 4` the receiver wrote the same tree with a matching hash, but the sender exited 1 after reaching its retry limit during batch verification. That faster transfer is not a pass and needs a sender pacing or retry investigation. A 3 GB model transfer remains untested.
