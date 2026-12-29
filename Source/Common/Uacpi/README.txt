uACPI 7.0.0, the interpreter for the programs in the ACPI tables. From https://github.com/uACPI/uACPI, MIT license (Original/LICENSE).

Original has the include and source directories of the release as they came: to update, replace them with those of a newer one. The
kernel compiles Original/source (see Builder.cpp of ApplicationBuilder). What uACPI needs from a system is in Kernel/Source/Core/AcpiHost.cpp.
