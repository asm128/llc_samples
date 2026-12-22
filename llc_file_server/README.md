# MELINA file server

This windowed application runs the LLC UDP server. Its existing `processEvents` pass routes each `EVENT_SYSTEM_File` request to `llc::serverFileEventProcess`; that adapter uses `eventExtractAndHandle` and sends a reply only when `fileEventApply` reports one. `llc::fileEventApply` owns the choice of file operation. The IDE routes file, process, and AI events in one pass over its received queue and uses the same adapter for file replies.

Build `llc_file_server` from `llc_samples.slnx` with `Debug|x64`. LLC master contains `llc_file_event_server.h`; build the sender and receiver against the same LLC revision because `FILE_EVENT` values changed to start at zero.

On Linux framebuffer builds the server runs without creating or drawing a window. MELINA starts the IDE on the same `/dev/fb0`; only the IDE owns that display. The server still updates `SServer` and processes file events on UDP port 9867. The Windows build keeps the server window and controls.

File-event payloads have concrete `Save(output)` and `Load(input)` implementations in LLC's `llc_event_file.h`. They compose fields with LLC's `saveView`/`savePOD` and `loadView`/`loadPOD` helpers. Rebuild both endpoints from the matching pinned LLC and `llc_samples` commits; the intermediate packed-header format from the earlier PR revision is incompatible.

Run from the intended working directory:

```powershell
llc_file_server.exe -serve D:\path\to\receive\root 9867
```

The root must already exist. The application changes its working directory to that root, so relative file-event names resolve there. The optional port defaults to `9867`. The window shows server status and has Stop, Restart, and Exit controls.

The receiver passes an `SFileServerStats` instance to the existing LLC file-event handler. It records event and file counts per source address and port, and appends each received event to `<root>/llc-file-events.tsv` before applying it. Mutation results are appended as a second row. Each row includes time, phase, source, event type, range, byte count, result, and file name; file content is omitted. The journal is flushed on each event so it survives an application exit or crash.

For a sender on the same Windows host, use the IPv4 address of the selected network adapter. In the local test, connecting to `127.0.0.1` failed with “The requested address is not valid in its context”; connecting to the host's active adapter address succeeded. The server must be listening on the chosen port.
