# File sender queue statistics

`SFileTreeSend::Stats` records how many files and directories the sender queued, plus the minimum and maximum files admitted during a queue pass containing at least one file. A queue pass is one call to `fileSendTreeQueueBatch`; it is a sender-side scheduling unit, not an event sent to the receiver. `MaxBatchFiles` caps concurrently pending files. The server therefore reports received events and source endpoints separately and cannot infer these queue-pass counts.
