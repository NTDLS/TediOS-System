# BuildTools: runs compilers

What the applications that build something share: `ApplicationBuilder`, `ImageBuilder` and [Visual Dev](../Guide/VisualDev.md).

In `Build.bat`: `BuildTools`.

| Include | What it has |
|---|---|
| `BuildTools/Strings.h` | `String`, a text that copies itself, `List<T>`, and `StringSet`, texts that are found fast |
| `BuildTools/Files.h` | `Files`: parts of paths, the files of a directory or a tree, reading, writing and copying |
| `BuildTools/Job.h` | `Job`: one run of a compiler. `RunAll()` runs many on all CPUs. `RunParallel()` does the same with a function |
| `BuildTools/ObjectState.h` | `ObjectState`: knows if an object must be compiled again |
| `BuildTools/Failure.h` | What happens when something goes wrong |

## Example

Compiles a file, but only when it or a header that it includes has changed:

```cpp
#include "Common/sprintf.H"
#include "Common/BuildTools/Files.h"
#include "Common/BuildTools/ObjectState.h"

extern "C" int ApplicationMain(void)
{
	char sCompiler[APPLICATION_MAX_PATH];	//A job needs the complete path.
	if(!FindInstalledApplication("gcc", sCompiler))
	{
		FailBuild("gcc is not there.");
	}
	Job Compile;
	Compile.Name = "Main.c";
	Compile.Executable = sCompiler;
	Compile.Directory = Files::Full(".");
	Compile.Output = Compile.Directory + "\\Main.o";
	Compile.Arguments = String("-c Main.c -o Main.o -MMD -MF ") + ObjectState::ListPath("Main.o");

	ObjectState State;
	if(State.IsCurrent(&Compile))
	{
		printf("Nothing has changed.\n");
		return 0;
	}
	ObjectState::Remove(&Compile);
	List<Job *> Jobs;
	Jobs.Add(&Compile);
	Job::RunAll(Jobs, ObjectState::Save);
	return 0;
}
```

## When something goes wrong

Nothing here returns an error, except `Job::Run()`. When a file is missing, a compiler fails or there is no memory, `FailBuild()` says why and **ends the application** with exit
code 1. So the code that builds does not have to check anything, but an application that must go on after an error can not use these functions for that.

`SetFailureHandler()` sets a function that displays the reason instead, or deletes what is not complete:

```cpp
static void OnFailure(const char *sReason)
{
	printf("*** BUILD FAILED *** %s\n", sReason);
}
```

An application can call `FailBuild()` too. Of two threads that fail at the same time, only the first says why.
