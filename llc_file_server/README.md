# LLC file server

`llc_file_server` is the file-event receiver for MELINA. It listens on UDP port 9867 by default and accepts only `SYSTEM_EVENT_File` packets. The IDE keeps its console and AI endpoint on port 9865.

Run `llc_file_server -serve <existing-root-directory> [port]`. The server changes its working directory to that root before listening. File event paths are handled by LLC's file-event API.

On Windows, build the `llc_file_server` target through `llc_samples.slnx` with Debug x64. On MELINA, build `llc_file_server.bin` with `llc_file_server/Makefile`, passing `LINK_FLAGS=-static` for a static image binary. MELINA boot integration is a separate change.
