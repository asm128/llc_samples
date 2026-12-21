# LLC file server

`llc_file_server` is the file-event receiver for MELINA. It listens on UDP port 9867 by default and accepts only `SYSTEM_EVENT_File` packets. The IDE keeps its console and AI endpoint on port 9865.

Run `llc_file_server -serve <existing-root-directory> [port]`. The server changes its working directory to that root before listening. It rejects absolute paths, parent (`..`) segments, backslashes, drive prefixes, and NUL bytes in requested names. Use a dedicated root directory; the server does not create symlinks or run uploaded files.

On Windows, build the `llc_file_server` target through `llc_samples.slnx` with Debug x64. On MELINA, `build_llc_ide_bundle.sh` first builds the shared framebuffer LLC library and then builds `llc_file_server.bin` with `llc_file_server/Makefile`. The boot script starts it in a dedicated `llc-files` directory under the selected writable stash, or under `/run/melina-status` when no writable stash exists. Permission mode changes are best effort on exFAT.
