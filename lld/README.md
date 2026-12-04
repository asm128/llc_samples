# LLD

`lld` is a separate GUI application. It reads `lld_bundle.json` for the bundle/package/project tree and file list, and currently reads `lld_plan.json` for execution. Select **RUN BUILD** in the window to run the complete plan. Each step must finish with exit code 0 before the next tool starts; a failed step stops the build. The window shows the tree, current step, exit status, and beginning of its output log. `llc_ide` is unchanged.

The left browser and file-content view come from the verified `llc_ide` file-action implementation at `llc_samples` commit `e234cc1c8926548792cba9efff73a2cb414b7749`. Browse folders, select a configuration `.json` file, and use its **O** action to open it in the file-content viewport. This copied browser is compiled into `lld`; the source `llc_ide` project is unchanged.

The bundle document contains no tool or command arguments. Packages contain projects; a project dependency names the package and project it requires:

```json
{
  "name": "bundle",
  "packages": [
    {"name": "pkg 1", "projects": [{"name": "prj 1", "files": ["one.cpp"]}]},
    {"name": "pkg 2", "projects": [{"name": "prj a", "files": ["a.cpp"]}]},
    {"name": "pkg 3", "projects": [{"name": "prj 2", "files": ["app.cpp"], "depends_on": ["pkg 2.prj a"]}]}
  ]
}
```

The current execution plan is an ordered array of direct tool invocations. It is a temporary execution input; compiler selection and shared/common/Debug/Release arguments have not yet been moved into IDE settings:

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
