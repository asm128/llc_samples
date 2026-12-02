# LLD

`lld` is a separate GUI application. It reads `lld_plan.json` from its working directory and runs one tool per **RUN NEXT** action. A step must finish with exit code 0 before the next step becomes available. The window shows the current step, its exit status, and the beginning of its output log. `llc_ide` is unchanged.

The plan is an ordered array of direct tool invocations:

```json
{
  "steps": [
    {
      "name": "Compile source",
      "tool": "<absolute compiler path>",
      "arguments": "<compiler arguments and source path>",
      "working_directory": "<project directory>",
      "output_log": "<absolute log path>"
    }
  ]
}
```

Compile, archive, and link are all steps of the same form. `tool` identifies an executable directly; no shell or build-system command is inserted. The plan owns the order and the host-specific arguments. `lld_core.h/.cpp` owns plan loading and process execution; the GUI uses that interface without embedding toolchain rules. Windows and Linux host runners are compiled from the same source. The current plan format uses an argument string, so host quoting rules apply. The tool path and log path must be valid for the host running `lld`.

Build the Windows app through the established `build.bat` interface, targeting `lld` in `llc_samples.slnx`. The `lld_core_test` project checks direct launch, output capture, and a nonzero child exit. Neither project changes `llc_ide`.
