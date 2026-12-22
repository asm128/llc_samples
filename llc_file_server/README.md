# MELINA file server

This windowed application runs the LLC UDP server and handles `SYSTEM_EVENT_File` requests through `llc::serverFileEventsProcess`. The IDE uses the same LLC receiver.

Build `llc_file_server` from `llc_samples.slnx` with `Debug|x64`. The checkout needs the LLC event-envelope branch with `llc_file_event_server.h` until that work is merged.

Run from the intended working directory:

```powershell
llc_file_server.exe -serve D:\path\to\receive\root 9867
```

The root must already exist. The application changes its working directory to that root, so relative file-event names resolve there. The optional port defaults to `9867`. The window shows server status and has Stop, Restart, and Exit controls.
