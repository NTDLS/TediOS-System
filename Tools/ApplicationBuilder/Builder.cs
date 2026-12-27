using System.Diagnostics;
using System.Security.Cryptography;
using System.Text;

namespace ApplicationBuilder
{
    /// <summary>
    /// Compiles and links the libraries and the applications. Each file is compiled once, and only when something has changed (see
    /// ObjectState). The objects stay in the directory Obj, which can always be deleted. Assembling and linking take no time, so they are
    /// always done, and for all libraries: also for one application.
    /// </summary>
    internal sealed class Builder
    {
        private static readonly string[] KernelDirectories = ["Core", "Drivers", "FileSystems", "HyperV", "Network", "Desktop", "USB", "Sound"];
        private static readonly string[] KernelLibraries = ["", "Crypto"];
        private static readonly string[] KernelAssemblies = ["Start", "BIOS", "ApStart"];   //The start comes first: it has the header.

        private const string AppsDirectory = "Apps";                                         //These are from FileSystem.
        private const string LibrariesDirectory = @"System\Libraries";
        private const string KernelSymbols = @"System\Kernel.sym";
        private const string HeadersDirectory = @"Development\Includes";

        private readonly Toolchain _applicationTools;
        private readonly Toolchain _kernelTools;
        private readonly Toolchain _driverTools;
        private readonly string _sourceDirectory;
        private readonly string _commonDirectory;
        private readonly List<string> _commonDirectories = [];  //That of TediOS, and those of applications outside of it.
        private readonly string _objectsDirectory;
        private readonly string _systemDirectory;
        private readonly string _driverSourcesDirectory;
        private readonly string _driversDirectory;
        private readonly string _versionsDirectory;
        private readonly string _developmentDirectory;          //For the linker in TediOS.
        private readonly List<string> _noteObjects = [];
        private readonly List<CopiedDirectory> _copiedDirectories = [];
        private readonly List<Library> _libraries = [];
        private readonly List<Driver> _drivers = [];
        private readonly Dictionary<string, Job> _compile = new(StringComparer.OrdinalIgnoreCase);      //By the path of the object.
        private readonly List<Job> _assemble = [];

        /// <param name="root">The directory of TediOS.</param>
        public Builder(string root, Toolchain applicationTools, Toolchain kernelTools, Toolchain driverTools)
        {
            _applicationTools = applicationTools;
            _kernelTools = kernelTools;
            _driverTools = driverTools;
            _sourceDirectory = Path.Combine(root, "Source");
            _commonDirectory = Path.Combine(_sourceDirectory, "Common");
            _objectsDirectory = Path.Combine(root, "Obj");
            _systemDirectory = Path.Combine(root, "FileSystem");
            _driverSourcesDirectory = Path.Combine(root, @"Source\Drivers");
            _driversDirectory = Path.Combine(_systemDirectory, @"System\Drivers");
            _versionsDirectory = Path.Combine(_objectsDirectory, "Libraries");
            _developmentDirectory = Path.Combine(_systemDirectory, @"Development\Libraries");
        }

        /// <param name="all">The targets are all applications that exist, others in FileSystem are deleted.</param>
        /// <param name="clean">Compiles everything in the repositories of the targets again.</param>
        public void Build(List<BuildTarget> targets, bool all, bool clean)
        {
            var timer = Stopwatch.StartNew();
            FindCommonDirectories(targets);
            foreach (var target in targets.Where(target => !target.IsKernel))
            {
                var file = GetSourcesFile(target);
                target.OutputDirectory = file.OutputDirectory ?? target.OutputDirectory;
                target.LinkerOptions = file.LinkerOptions;
            }
            var onDemand = all ? targets.Where(target => target.Libraries.Any(IsOnDemand)).ToList() : [];
            targets.RemoveAll(onDemand.Contains);
            DeleteApplications(targets, all ? targets.Concat(onDemand).Select(GetFileSystem) : []);

            bool hasApplications = targets.Any(target => !target.IsKernel);
            if (hasApplications)
            {
                AddLibraries(targets);
                AddAssembly(_applicationTools, StartObject, Path.Combine(_commonDirectory, @"Application\Start.asm"));
                _noteObjects.AddRange(AddCommon(_applicationTools, "Common", "Application"));
            }
            foreach (var target in targets)
            {
                AddTarget(target);
            }

            var state = new ObjectState();
            List<string> cleaned = clean ? [.. targets.Concat(onDemand).Select(target => target.SourceRoot + '\\').Distinct(StringComparer.OrdinalIgnoreCase)] : [];
            var changed = _compile.Values.Where(job => cleaned.Any(root => job.Directory.StartsWith(root, StringComparison.OrdinalIgnoreCase)) || !state.IsCurrent(job)).OrderBy(job => job.Name).ToList();
            if (changed.Count > 0)
            {
                Console.WriteLine($"Compiling {changed.Count} of {_compile.Count} files...");
            }
            changed.ForEach(ObjectState.Remove);
            Job.RunAll(changed, ObjectState.Save);
            Job.RunAll(_assemble);

            Console.WriteLine("Linking...");
            LinkLibraries();
            if (targets.Find(target => target.IsKernel) is { } kernel)
            {
                AddSymbols(kernel);
            }
            Job.RunAll(targets.Select(GetLinkJob).Concat(_drivers.Select(GetLinkJob)).Concat(targets.Where(target => target.IsKernel).Select(GetSymbolsJob)));
            _drivers.ForEach(driver => CheckConstructors(driver.Name, GetOutput(driver)));
            Parallel.ForEach(targets.Where(target => !target.IsKernel && GetUserObjects(target).Count == 0),
                target => CheckConstructors(target.Name, GetOutput(target)));
            if (hasApplications)
            {
                WriteDevelopmentFiles();
            }

            string kernelText = targets.Any(target => target.IsKernel) ? $"the kernel, {_drivers.Count} drivers, " : "";
            string what = targets.Count == 1 ? Path.GetFileName(GetOutput(targets[0]))
                : $"{kernelText}{targets.Count(target => !target.IsKernel)} applications and {_libraries.Count} libraries";
            Console.WriteLine($"Build succeeded: {what}, {timer.Elapsed.TotalSeconds:0.0} seconds");
            onDemand.ForEach(CheckOnDemand);
        }

        /// <summary>Applications outside of TediOS can bring libraries of their own, in the Source\Common next to their Source\Apps.</summary>
        private void FindCommonDirectories(List<BuildTarget> targets)
        {
            var others = targets.Select(target => Path.Combine(target.SourceRoot, "Common")).Where(Directory.Exists).Order(StringComparer.OrdinalIgnoreCase);
            _commonDirectories.AddRange(others.Prepend(_commonDirectory).Distinct(StringComparer.OrdinalIgnoreCase));
        }

        /// <summary>
        /// Where an application finds "Common/STDLib.H": first in its own Source, then in that of TediOS. Outside of TediOS, a header in Common can also
        /// use one of TediOS as if they were next to each other: "../Forms/Forms.h". For that, any directory in Common of TediOS will do.
        /// </summary>
        private CompilerOptions GetSourceOptions(string sourceRoot)
        {
            string system = $" -I\"{_sourceDirectory}\"";
            return new CompilerOptions(IsOfSystem(sourceRoot) ? system : $" -I\"{sourceRoot}\"{system}{GetNeighborOption()}");
        }

        private string GetNeighborOption()
        {
            return $" -I\"{Path.Combine(_commonDirectory, "Application")}\"";
        }

        private bool IsOfSystem(string sourceRoot)
        {
            return sourceRoot.Equals(_sourceDirectory, StringComparison.OrdinalIgnoreCase);
        }

        /// <summary>The name of a library that only the Build.bat of an application that uses it builds, see SourcesFile.</summary>
        private bool IsOnDemand(string name)
        {
            return _commonDirectories.Any(common => SourcesFile.ForLibrary(common, name).IsOnDemand);
        }

        /// <summary>The kernel does not start an application that was linked with another version of a library.</summary>
        private void CheckOnDemand(BuildTarget target)
        {
            string output = GetOutput(target);
            if (!File.Exists(output))
            {
                return;
            }
            byte[] data = File.ReadAllBytes(output);
            var interfaces = target.Libraries.Append(Library.SystemName).Select(FindLibrary).OfType<Library>().Where(library => !library.IsArchive)
                .Select(library => library.Interface);
            if (interfaces.Any(text => data.AsSpan().IndexOf(Encoding.ASCII.GetBytes(text)) < 0))
            {
                Console.WriteLine($"{Path.GetFileName(output)} was built with other versions of the libraries, and can not start. Build it again: "
                    + Path.Combine(target.Directory, "Build.bat"));
            }
        }

        /// <summary>
        /// The part of the disk that a repository brings, which gets what is built from its Source: TediOS has one, and so have applications outside of it.
        /// Images\Build.bat combines them.
        /// </summary>
        private static string GetFileSystem(string sourceDirectory)
        {
            return Path.Combine(Path.GetDirectoryName(sourceDirectory)!, "FileSystem");
        }

        private static string GetFileSystem(BuildTarget target)
        {
            return GetFileSystem(target.SourceRoot);
        }

        private static string GetFileSystem(Library library)
        {
            return GetFileSystem(Path.GetDirectoryName(library.CommonDirectory)!);
        }

        /// <summary>Never leave a stale application behind to be mistaken for a good build.</summary>
        /// <param name="complete">Those of which all applications are built. Others in them do not exist any more.</param>
        private void DeleteApplications(List<BuildTarget> targets, IEnumerable<string> complete)
        {
            Directory.CreateDirectory(_versionsDirectory);
            foreach (string fileSystem in complete.Distinct(StringComparer.OrdinalIgnoreCase))
            {
                DeleteFiles(Path.Combine(fileSystem, AppsDirectory), "*.bxe");
                DeleteFiles(Path.Combine(fileSystem, LibrariesDirectory), "*" + Library.Extension);
            }
            if (targets.Any(target => target.IsKernel))
            {
                Directory.CreateDirectory(_driversDirectory);
                DeleteFiles(_driversDirectory, "*" + Driver.Extension);
            }
            foreach (var target in targets)
            {
                Directory.CreateDirectory(Path.GetDirectoryName(GetOutput(target))!);
                File.Delete(GetOutput(target));
            }
        }

        private static void DeleteFiles(string directory, string pattern)
        {
            foreach (string file in Directory.Exists(directory) ? Directory.GetFiles(directory, pattern) : [])
            {
                File.Delete(file);
            }
        }

        /// <summary>
        /// What the linker in TediOS needs for an application: its start, the linker script, and the options. Main.rsp is for an application with
        /// a main(), which uses Newlib, and Application.rsp for one with an ApplicationMain(). The paths in them are on the current disk.
        /// </summary>
        private void WriteDevelopmentFiles()
        {
            const string directory = "/Development/Libraries";
            const string libraries = "/System/Libraries";
            const string cLibrary = "NEWLIB";

            Directory.CreateDirectory(_developmentDirectory);
            var copies = _noteObjects.Append(StartObject).Append(LinkerScript).Concat(FindLibrary(cLibrary)?.UserObjects ?? []);
            foreach (string path in copies)
            {
                File.Copy(path, Path.Combine(_developmentDirectory, GetDevelopmentName(path)), true);
            }
            Job.RunAll([GetStripJob()]);
            foreach (var archive in _libraries.Where(library => library.ArchivePath != null))
            {
                string target = Path.Combine(GetFileSystem(archive), archive.ArchivePath!);
                Directory.CreateDirectory(Path.GetDirectoryName(target)!);
                File.Copy(GetOutput(archive), target, true);
            }
            CopyDirectories();
            string start = $"{_applicationTools.LinkerOptions} -e start {SharedOptions} -rpath-link {libraries}\n-T {directory}/{Path.GetFileName(LinkerScript)}\n"
                + string.Concat(_noteObjects.Append(StartObject).Select(path => $"{directory}/{GetDevelopmentName(path)}\n"));
            string system = $"{libraries}/{Library.SystemName}{Library.Extension}\n";
            File.WriteAllText(Path.Combine(_developmentDirectory, "Application.rsp"), start + system);
            if (FindLibrary(cLibrary) is { } library)
            {
                string objects = string.Concat(library.UserObjects.Select(path => $"{directory}/{GetDevelopmentName(path)}\n"));
                File.WriteAllText(Path.Combine(_developmentDirectory, "Main.rsp"), $"{start}{objects}{libraries}/{cLibrary}{Library.Extension}\n{system}");
            }
        }

        /// <summary>The functions of the compiler, without their debug information, which is most of the file.</summary>
        private Job GetStripJob()
        {
            string output = Path.Combine(_developmentDirectory, Path.GetFileName(_applicationTools.CompilerLibrary));
            return new Job
            {
                Name = Path.GetFileName(output),
                Executable = _applicationTools.Stripper,
                Arguments = $"-g -o \"{output}\" \"{_applicationTools.CompilerLibrary}\"",
                Directory = _objectsDirectory,
                Output = output
            };
        }

        /// <summary>
        /// What Library.txt and Application.txt copy, like the headers for a compiler in TediOS. All headers for it come from here, so others
        /// are of files that do not exist any more. Only those of repositories with libraries: all of these are always built.
        /// </summary>
        private void CopyDirectories()
        {
            var copied = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
            foreach (var directory in _copiedDirectories)
            {
                foreach (string path in GetCopiedFiles(directory))
                {
                    string name = path == directory.Source ? Path.GetFileName(path) : Path.GetRelativePath(directory.Source, path);
                    string target = Path.Combine(directory.Target, name);
                    if (copied.Add(target))
                    {
                        Directory.CreateDirectory(Path.GetDirectoryName(target)!);
                        File.Copy(path, target, true);
                    }
                }
            }
            foreach (string headers in _commonDirectories.Select(common => Path.Combine(GetFileSystem(Path.GetDirectoryName(common)!), HeadersDirectory)).Where(Directory.Exists))
            {
                foreach (string path in Directory.GetFiles(headers, "*", SearchOption.AllDirectories).Where(path => !copied.Contains(path)))
                {
                    File.Delete(path);
                }
            }
        }

        private static string[] GetCopiedFiles(CopiedDirectory directory)
        {
            if (File.Exists(directory.Source))
            {
                return [directory.Source];
            }
            if (directory.HeadersOnly)
            {
                //The resources are only for the library.
                return [.. Directory.GetFiles(directory.Source, "*.h").Where(path => Path.GetFileName(path) != ResourceFile.Name + ".h")];
            }
            return Directory.GetFiles(directory.Source, "*", SearchOption.AllDirectories);
        }

        /// <summary>The start of all applications is start.obj, and that of those with a main() is Start.o. Here the last one is Main.o.</summary>
        private string GetDevelopmentName(string path)
        {
            return path == StartObject || _noteObjects.Contains(path) || path == LinkerScript ? Path.GetFileName(path) : "Main.o";
        }

        private string GetOutput(BuildTarget target)
        {
            return target.IsKernel ? Path.Combine(_systemDirectory, "KERNEL.BIN") : Path.Combine(GetFileSystem(target), target.OutputDirectory, target.Name + ".bxe");
        }

        /// <summary>The same for every application, and linked first.</summary>
        private string StartObject => Path.Combine(_objectsDirectory, "start.obj");

        /// <summary>For applications and libraries.</summary>
        private string LinkerScript => Path.Combine(_commonDirectory, @"Application\link.ld");

        /// <summary>The file for the kernel, and also for the linker, when something uses the library.</summary>
        private string GetOutput(Library library)
        {
            return library.IsArchive ? Path.Combine(_versionsDirectory, library.Name + ".a")
                : Path.Combine(GetFileSystem(library), LibrariesDirectory, library.Name + Library.Extension);
        }

        /// <summary>
        /// Each directory in Common with sources is a library. The files in Common itself and the application library are one.
        /// Library.txt in the directory can add more, see SourcesFile. Applications outside of TediOS can bring more libraries.
        /// </summary>
        /// <param name="targets">One that is on demand is only added when one of these names it.</param>
        private void AddLibraries(List<BuildTarget> targets)
        {
            const string api = @"Application\API";
            AddLibrary(new Library { Name = Library.SystemName, CommonDirectory = _commonDirectory, Directories = [new(""), new(api)], HeaderDirectories = ["", "Application", api] });
            foreach (string path in _commonDirectories.SelectMany(common => Directory.GetDirectories(common).Order(StringComparer.OrdinalIgnoreCase)))
            {
                string common = Path.GetDirectoryName(path)!;
                string name = Path.GetFileName(path);
                var file = SourcesFile.ForLibrary(common, name);
                if (file.IsOnDemand && !targets.Any(target => target.Libraries.Contains(name, StringComparer.OrdinalIgnoreCase)))
                {
                    continue;
                }
                AddCopiedDirectories(file, GetFileSystem(Path.GetDirectoryName(common)!));
                var library = new Library
                {
                    Name = name.ToUpperInvariant(),
                    CommonDirectory = common,
                    Directories = [new(name), .. file.SourceDirectories],
                    HeaderDirectories = [name, .. file.UserIncludeDirectories.SelectMany(directory => GetWithSubdirectories(common, directory))],
                    CompilerOptions = file.CompilerOptions,
                    LastOptions = new CompilerOptions(file.LastOptions, file.LastCppOptions),
                    SourceFiles = file.SourceFiles,
                    IsArchive = file.IsArchive,
                    ArchivePath = file.ArchivePath,
                    ExcludedFiles = file.ExcludedFiles,
                    IsSeparate = file.IsSeparate,
                    HasConstructors = file.HasConstructors,
                    NamedLibraries = file.UsedLibraries,
                    UserOptions = new CompilerOptions(file.UserOptions, file.UserCppOptions),
                    UserDirectories = file.UserSourceDirectories
                };
                if (name != "Application" && (file.SourceDirectories.Count > 0 || Directory.GetFiles(path).Any(IsSource)))    //That one has what goes into each file, see Build().
                {
                    AddLibrary(library);
                }
            }
            _libraries.ForEach(AddLibrarySources);
        }

        private void AddLibrary(Library library)
        {
            if (FindLibrary(library.Name) is { } other)
            {
                throw new BuildException($"There are two libraries with the name {library.Name}, in {other.CommonDirectory} and in {library.CommonDirectory}");
            }
            _libraries.Add(library);
        }

        /// <summary>Once all libraries are known: the options can come from another one.</summary>
        private void AddLibrarySources(Library library)
        {
            var options = new CompilerOptions(library.CompilerOptions) + GetCLibraryOptions(library.NamedLibraries, library.IsSeparate) + library.LastOptions
                + new CompilerOptions(library.CommonDirectory == _commonDirectory ? "" : GetNeighborOption());
            library.ExcludedFiles.UnionWith(library.SourceFiles.Keys);
            var objects = library.Directories.SelectMany(directory =>
                AddCommon(library, directory, options, library.ExcludedFiles));
            var files = library.SourceFiles.Select(file =>
                AddSource(_applicationTools, library.CommonDirectory, file.Key, GetCommonObjects("Common", Path.GetDirectoryName(file.Key)!), options, file.Value));
            library.Objects.AddRange(SortByName(objects.Concat(files)));
            library.UserObjects.AddRange(SortByName(library.UserDirectories.SelectMany(directory =>
                AddCommon(library, directory, library.UserOptions))));
        }

        /// <summary>A directory of a library, from its Source\Common.</summary>
        private List<string> AddCommon(Library library, SourceDirectory directory, CompilerOptions options, HashSet<string>? excluded = null)
        {
            return AddSources(_applicationTools, library.CommonDirectory, directory.Path, GetCommonObjects("Common", directory.Path), options, directory.Options, excluded);
        }

        /// <summary>The path of a directory in Common, and those of all in it.</summary>
        private static IEnumerable<string> GetWithSubdirectories(string common, string name)
        {
            return Directory.GetDirectories(Path.Combine(common, name), "*", SearchOption.AllDirectories)
                .Select(path => Path.GetRelativePath(common, path)).Prepend(name);
        }

        /// <summary>
        /// Where code from others finds the headers of the C library: those of the separate one that it names, otherwise CRuntime.
        /// </summary>
        /// <param name="names">Libraries, also those that are not a C library.</param>
        /// <param name="isCLibrary">It is one itself, and only uses its own headers.</param>
        private CompilerOptions GetCLibraryOptions(IEnumerable<string> names, bool isCLibrary = false)
        {
            var options = FindSeparate(names).Aggregate(new CompilerOptions(), (sum, library) => sum + library.UserOptions);
            return isCLibrary || options.All.Length > 0 ? options : new CompilerOptions($" -I\"{Path.Combine(_commonDirectory, "CRuntime")}\"");
        }

        private IEnumerable<Library> FindSeparate(IEnumerable<string> names)
        {
            return names.Select(FindLibrary).OfType<Library>().Where(library => library.IsSeparate);
        }

        private Library? FindLibrary(string name)
        {
            return _libraries.Find(library => library.Name.Equals(name, StringComparison.OrdinalIgnoreCase));
        }

        /// <summary>Links the libraries, first those that others use.</summary>
        private void LinkLibraries()
        {
            FindUsedLibraries();
            var linked = new HashSet<Library>();
            while (linked.Count < _libraries.Count)
            {
                var ready = _libraries.Where(library => !linked.Contains(library) && library.Libraries.All(linked.Contains)).ToList();
                if (ready.Count == 0)
                {
                    var rest = _libraries.Where(library => !linked.Contains(library));
                    throw new BuildException("These libraries use each other: "
                        + string.Join(", ", rest.Select(library => $"{library.Name} ({string.Join(", ", library.Libraries.Select(used => used.Name))})")));
                }
                var shared = ready.Where(library => !library.IsArchive).ToList();
                shared.ForEach(library => library.Interface = GetInterface(library));
                Job.RunAll(shared.Select(GetLinkJob).Concat(ready.Where(library => library.IsArchive && !IsArchiveCurrent(library)).Select(GetArchiveJob)));
                Parallel.ForEach(shared.Where(library => !library.HasConstructors), library => CheckConstructors(library.Name, GetOutput(library)));
                linked.UnionWith(ready);
            }
        }

        /// <summary>Large ones take seconds, so they are only made again when an object is newer or others are in it.</summary>
        private bool IsArchiveCurrent(Library library)
        {
            string output = GetOutput(library);
            string listPath = GetArchiveList(library);
            return File.Exists(output) && File.Exists(listPath) && File.ReadAllText(listPath) == string.Join('\n', library.Objects)
                && library.Objects.All(path => File.GetLastWriteTimeUtc(path) < File.GetLastWriteTimeUtc(output));
        }

        /// <summary>The objects that are in it.</summary>
        private string GetArchiveList(Library library)
        {
            return GetOutput(library) + ".objects";
        }

        /// <summary>
        /// Adds all to a new file, also those with the same name. Without a place in TediOS it only has the paths of the objects (T): a copy of them can
        /// be hundreds of MB. Those are from the directory of the archive, so it is made there.
        /// </summary>
        private Job GetArchiveJob(Library library)
        {
            string output = GetOutput(library);
            File.Delete(output);
            File.WriteAllText(GetArchiveList(library), string.Join('\n', library.Objects));
            return new Job
            {
                Name = library.Name,
                Executable = _applicationTools.Archiver,
                Arguments = $"qcsD{(library.ArchivePath == null ? "T" : "")} \"{Path.GetFileName(output)}\" {string.Join(' ', library.Objects.Select(path => $"\"{Path.GetRelativePath(_versionsDirectory, path)}\""))}",
                ArgumentsFile = output + ".txt",
                Directory = _versionsDirectory,
                Output = output
            };
        }

        /// <summary>A library uses another one when its objects need something that only the other one has.</summary>
        private void FindUsedLibraries()
        {
            //What an archive needs is found when something is linked with it. Large ones take long to read.
            var needed = _libraries.Where(library => !library.IsArchive).ToHashSet();
            needed.UnionWith(needed.SelectMany(library => FindSeparate(library.NamedLibraries)).ToList());
            var symbols = _libraries.AsParallel().AsOrdered()
                .Select(library => library.Objects.Where(_ => needed.Contains(library)).SelectMany(path => new ElfFile(path).Symbols).Where(symbol => symbol.IsGlobal).ToList()).ToList();
            var defined = symbols.Select(list => list.Where(symbol => symbol.IsDefined).Select(symbol => symbol.Name).ToHashSet()).ToList();
            for (int index = 0; index < _libraries.Count; index++)
            {
                var missing = symbols[index].Where(symbol => !symbol.IsDefined).Select(symbol => symbol.Name).ToHashSet();
                missing.ExceptWith(defined[index]);
                var library = _libraries[index];
                if (library.IsArchive)
                {
                    continue;
                }
                var named = FindSeparate(library.NamedLibraries).ToList();
                library.Libraries.AddRange(named);
                named.ForEach(used => missing.ExceptWith(defined[_libraries.IndexOf(used)]));
                library.Libraries.AddRange(_libraries.Where((other, number) => number != index && !other.IsSeparate && !other.IsArchive && defined[number].Overlaps(missing)));
            }
        }

        /// <summary>See Library.Interface.</summary>
        private string GetInterface(Library library)
        {
            return $"{library.Name}_{HashHeaders(library.HeaderDirectories.Select(name => Path.Combine(library.CommonDirectory, name)), library.Libraries)}";
        }

        /// <param name="libraries">Their interfaces count too.</param>
        private static string HashHeaders(IEnumerable<string> directories, List<Library> libraries)
        {
            using var hash = IncrementalHash.CreateHash(HashAlgorithmName.SHA256);
            var headers = directories.SelectMany(path => Directory.GetFiles(path))
                .Where(path => Path.GetExtension(path).Equals(".h", StringComparison.OrdinalIgnoreCase));
            foreach (string path in headers.Order(StringComparer.OrdinalIgnoreCase))
            {
                hash.AppendData(File.ReadAllBytes(path));
            }
            libraries.ForEach(used => hash.AppendData(Encoding.ASCII.GetBytes(used.Interface)));
            return Convert.ToHexString(hash.GetHashAndReset(), 0, 8);
        }

        /// <summary>The libraries that an application is linked with: those in its Build.bat, and the one that all of them use.</summary>
        private List<Library> GetLibraries(BuildTarget target)
        {
            return target.Libraries.Append(Library.SystemName)
                .Select(name => FindLibrary(name)
                    ?? throw new BuildException($"{target.Name} uses the library {name}, which is in none of these: {string.Join(", ", _commonDirectories)}"))
                .ToList();
        }

        /// <summary>For everything without code that calls the constructors of its global objects.</summary>
        private static void CheckConstructors(string name, string path)
        {
            if (new ElfFile(path).FindSection(".init_array") is { Size: > 0 })
            {
                File.Delete(path);
                throw new BuildException($"{name} has a global object with a constructor. Nothing calls those, make it a pointer.");
            }
        }

        /// <summary>
        /// Finds all sources of a target. The objects with the start come first. The others are by name, so that the same files always give
        /// exactly the same application.
        /// </summary>
        private void AddTarget(BuildTarget target)
        {
            string directory = Path.Combine(_objectsDirectory, target.Name);
            Directory.CreateDirectory(directory);

            if (target.IsKernel)
            {
                foreach (string name in KernelAssemblies)
                {
                    string output = Path.Combine(directory, name.ToLowerInvariant() + ".obj");
                    AddAssembly(_kernelTools, output, Path.Combine(target.SourceDirectory, "Core", name + ".asm"));
                    target.Objects.Add(output);
                }

                var objects = KernelDirectories.SelectMany(name => AddSources(_kernelTools, target.SourceDirectory, name, directory));
                target.Objects.AddRange(SortByName(objects.Concat(KernelLibraries.SelectMany(name => AddCommon(_kernelTools, "KernelCommon", name)))));
                AddDrivers();
            }
            else
            {
                target.Objects.Add(StartObject);

                //From the directory Apps, so that errors say which application they are in.
                string apps = Path.GetDirectoryName(target.Directory)!;
                target.Objects.AddRange(GetUserObjects(target));
                var file = GetSourcesFile(target);
                AddCopiedDirectories(file, GetFileSystem(target));
                var options = new CompilerOptions(file.CompilerOptions) + GetCLibraryOptions(target.Libraries)
                    + new CompilerOptions(file.LastOptions, file.LastCppOptions) + GetSourceOptions(target.SourceRoot);
                file.ExcludedFiles.UnionWith(file.SourceFiles.Keys);
                var objects = new List<string>();
                if (Directory.Exists(target.SourceDirectory))
                {
                    objects.AddRange(AddSources(_applicationTools, apps, Path.GetRelativePath(apps, target.SourceDirectory), directory, options));
                }
                foreach (var source in file.SourceDirectories)
                {
                    objects.AddRange(AddSources(_applicationTools, apps, source.Path, directory, options, source.Options, file.ExcludedFiles));
                }
                objects.AddRange(file.SourceFiles.Select(source => AddSource(_applicationTools, apps, source.Key, directory, options, source.Value)));
                target.Objects.AddRange(SortByName(objects));
            }
        }

        /// <summary>
        /// Each directory in Source\Drivers is a driver, except Common, which has what several of them use. Driver.txt in the directory can add more
        /// sources, see SourcesFile. They are always built together with the kernel.
        /// </summary>
        private void AddDrivers()
        {
            foreach (string name in Directory.GetDirectories(_driverSourcesDirectory).Select(path => Path.GetFileName(path)).Order(StringComparer.OrdinalIgnoreCase))
            {
                if (name.Equals("Common", StringComparison.OrdinalIgnoreCase))
                {
                    continue;
                }
                string objectDirectory = Directory.CreateDirectory(Path.Combine(_objectsDirectory, "Drivers", name)).FullName;
                var file = SourcesFile.ForDriver(_driverSourcesDirectory, name);
                var options = new CompilerOptions(file.CompilerOptions) + new CompilerOptions(file.LastOptions, file.LastCppOptions);
                file.ExcludedFiles.UnionWith(file.SourceFiles.Keys);
                var objects = file.SourceDirectories.Prepend(new SourceDirectory(name)).SelectMany(source =>
                    AddSources(_driverTools, _driverSourcesDirectory, source.Path, objectDirectory, options, source.Options, file.ExcludedFiles));
                var files = file.SourceFiles.Select(source => AddSource(_driverTools, _driverSourcesDirectory, source.Key, objectDirectory, options, source.Value));
                _drivers.Add(new Driver(name, SortByName(objects.Concat(files)).ToList()));
            }
        }

        private static SourcesFile GetSourcesFile(BuildTarget target)
        {
            return SourcesFile.ForApplication(Path.GetDirectoryName(target.Directory)!, Path.GetFileName(target.Directory));
        }

        /// <summary>What its libraries add to it, like the start of a C application.</summary>
        private List<string> GetUserObjects(BuildTarget target)
        {
            return target.Libraries.Select(FindLibrary).OfType<Library>().SelectMany(library => library.UserObjects).ToList();
        }

        private static IEnumerable<string> SortByName(IEnumerable<string> paths)
        {
            return paths.OrderBy(Path.GetFileName, StringComparer.OrdinalIgnoreCase);
        }

        private void AddAssembly(Toolchain tools, string output, string source)
        {
            _assemble.Add(new Job
            {
                Name = source,
                Executable = tools.Assembler,
                Arguments = $"{tools.AssemblerOptions} -o \"{output}\" \"{source}\"",
                Directory = Path.GetDirectoryName(source)!,
                Output = output
            });
        }

        /// <summary>
        /// A directory in Common of TediOS, or Common itself without a name. The kernel has objects of its own, which do not use the registers of the
        /// FPU and SSE.
        /// </summary>
        private IEnumerable<string> AddCommon(Toolchain tools, string objectDirectory, string name, CompilerOptions? options = null, string lastOptions = "",
            HashSet<string>? excluded = null)
        {
            return AddSources(tools, _commonDirectory, name, GetCommonObjects(objectDirectory, name), options, lastOptions, excluded);
        }

        private string GetCommonObjects(string objectDirectory, string name)
        {
            return Directory.CreateDirectory(Path.Combine(_objectsDirectory, objectDirectory, name)).FullName;
        }

        private static bool IsSource(string path)
        {
            string extension = Path.GetExtension(path);
            return extension.Equals(".cpp", StringComparison.OrdinalIgnoreCase) || extension is ".cc" or ".cxx" or ".S" or ".c";
        }

        /// <summary>Adds the sources in a directory, and returns their objects.</summary>
        /// <param name="baseDirectory">Where the compiler runs: __FILE__ and errors have the path from there.</param>
        /// <param name="options">For the compiler, after those of the toolchain.</param>
        /// <param name="lastOptions">After all others.</param>
        /// <param name="excluded">Files that are not compiled, from baseDirectory.</param>
        private List<string> AddSources(Toolchain tools, string baseDirectory, string subDirectory, string objectDirectory, CompilerOptions? options = null,
            string lastOptions = "", HashSet<string>? excluded = null)
        {
            var objects = new List<string>();
            options ??= new CompilerOptions();
            if (MakeCode(Path.Combine(baseDirectory, subDirectory)))
            {
                //Libraries do not have the first one otherwise. Only here, because every other command stays the same without them.
                options = options with { All = $"{options.All} -I\"{_sourceDirectory}\"" };
            }
            foreach (string path in Directory.GetFiles(Path.Combine(baseDirectory, subDirectory)))
            {
                string source = Path.GetRelativePath(baseDirectory, path);
                if (IsSource(path) && excluded?.Contains(source) != true)
                {
                    objects.Add(AddSource(tools, baseDirectory, source, objectDirectory, options, lastOptions));
                }
            }
            return objects;
        }

        /// <summary>Makes the sources of Resources.yaml and of all forms in a directory, next to them. False if there are none.</summary>
        private bool MakeCode(string directory)
        {
            string resources = Path.Combine(directory, ResourceFile.FileName);
            bool hasResources = File.Exists(resources);
            if (hasResources)
            {
                MakeCode(resources, () => new ResourceFile(resources).Generate());
            }
            //Of TediOS, or of applications outside of it.
            bool isLibrary = string.Equals(Path.GetFileName(Path.GetDirectoryName(directory)), "Common", StringComparison.OrdinalIgnoreCase);
            string[] forms = Directory.GetFiles(directory, "*" + FormFile.Extension);
            foreach (string form in forms)
            {
                MakeCode(form, () => new FormGenerator(form, hasResources ? resources : null, isLibrary).Generate());
            }
            return hasResources || forms.Length > 0;
        }

        /// <summary>The error has the file and the line, like one of the compiler.</summary>
        private static void MakeCode(string path, Action make)
        {
            try
            {
                make();
            }
            catch (CodeException ex)
            {
                throw new BuildException($"{path}:{Math.Max(ex.Line, 1)}: error: {ex.Message}");
            }
        }

        /// <summary>Adds one file, and returns its object. See AddSources.</summary>
        private string AddSource(Toolchain tools, string baseDirectory, string source, string objectDirectory, CompilerOptions options, string lastOptions)
        {
            bool isC = Path.GetExtension(source) == ".c";
            string allOptions = $"{(isC ? tools.CCompilerOptions : tools.CompilerOptions)}{options.All}{(isC ? "" : options.Cpp)}{lastOptions}";
            string output = Path.Combine(objectDirectory, Path.GetFileNameWithoutExtension(source) + ".o");
            if (_compile.TryGetValue(output, out var existing) && (existing.Name != source || !existing.Directory.Equals(baseDirectory, StringComparison.OrdinalIgnoreCase)))
            {
                throw new BuildException($"Two files make the same object: {Path.Combine(existing.Directory, existing.Name)} and {Path.Combine(baseDirectory, source)}");
            }
            _compile[output] = new Job
            {
                Name = source,
                Executable = isC ? tools.CCompiler : tools.Compiler,
                Arguments = $"-c \"{source}\" {allOptions} -MMD -MF \"{ObjectState.GetListPath(output)}\" -o \"{output}\"",
                Directory = baseDirectory,
                Output = output
            };
            return output;
        }

        /// <summary>
        /// Gives the kernel a table with the names and addresses of all its functions and variables, where it finds what a driver uses. It is a file for
        /// the assembler, because only the linker knows the addresses.
        /// </summary>
        private void AddSymbols(BuildTarget kernel)
        {
            var symbols = kernel.Objects.Where(path => path.EndsWith(".o", StringComparison.OrdinalIgnoreCase)).AsParallel()
                .SelectMany(path => new ElfFile(path).Symbols).Where(symbol => symbol is { IsGlobal: true, IsDefined: true }).Select(symbol => symbol.Name)
                .ToHashSet();
            foreach (var driver in _drivers)
            {
                CheckSymbols(driver, symbols);
            }

            string source = Path.Combine(_objectsDirectory, kernel.Name, "Symbols.asm");
            string output = Path.Combine(_objectsDirectory, kernel.Name, "symbols.obj");
            string[] sorted = [.. symbols.Order(StringComparer.Ordinal)];
            string kernelInterface = GetInterface(kernel);
            var text = new StringBuilder("bits 64\nsection .rodata\nglobal gKernelSymbols, gKernelSymbolCount, gKernelInterface\nalign 8\ngKernelSymbols:\n");
            for (int index = 0; index < sorted.Length; index++)
            {
                text.Append($"extern ${sorted[index]}\ndq N{index}, ${sorted[index]}\n");
            }
            text.Append($"gKernelSymbolCount: dd {sorted.Length}\ngKernelInterface: db '{kernelInterface}', 0\n");
            for (int index = 0; index < sorted.Length; index++)
            {
                text.Append($"N{index}: db '{sorted[index]}', 0\n");
            }
            File.WriteAllText(source, text.ToString());
            _assemble.Clear();
            AddAssembly(_kernelTools, output, source);
            Job.RunAll(_assemble);
            kernel.Objects.Add(output);

            //Only StartDriver() can be seen from outside. The version is in a script, see GetLinkJob(Library).
            File.WriteAllText(DriverVersion, $"{kernelInterface} {{ global: StartDriver; local: *; }};{Environment.NewLine}");
        }

        private string DriverVersion => Path.Combine(_objectsDirectory, @"Drivers\Drivers.ver");

        /// <summary>The linker makes it: where the addresses are that the kernel fills in.</summary>
        private const string LinkerTable = "_GLOBAL_OFFSET_TABLE_";

        /// <summary>The linker does not know the kernel, so it can not say that something is missing.</summary>
        private static void CheckSymbols(Driver driver, HashSet<string> kernelSymbols)
        {
            var symbols = driver.Objects.SelectMany(path => new ElfFile(path).Symbols).Where(symbol => symbol.IsGlobal).ToList();
            var defined = symbols.Where(symbol => symbol.IsDefined).Select(symbol => symbol.Name).ToHashSet();
            string[] missing = symbols.Where(symbol => !symbol.IsDefined && !defined.Contains(symbol.Name) && !kernelSymbols.Contains(symbol.Name))
                .Select(symbol => symbol.Name).Where(name => name != LinkerTable).Distinct().ToArray();
            if (missing.Length > 0)
            {
                throw new BuildException($"The driver {driver.Name} uses something that the kernel does not have: {string.Join(", ", missing)}");
            }
            if (!defined.Contains("StartDriver"))
            {
                throw new BuildException($"The driver {driver.Name} has no StartDriver().");
            }
        }

        /// <summary>
        /// Changes with every change in a header of the kernel. A driver knows its structures from them, so the kernel only loads one with the same
        /// interface.
        /// </summary>
        private string GetInterface(BuildTarget kernel)
        {
            var directories = KernelDirectories.Select(name => Path.Combine(kernel.SourceDirectory, name)).Append(_commonDirectory);
            return $"KERNEL_{HashHeaders(directories, [])}";
        }

        private string GetOutput(Driver driver)
        {
            return Path.Combine(_driversDirectory, driver.Name + Driver.Extension);
        }

        /// <summary>What it uses of the kernel stays open, see AddSymbols.</summary>
        private Job GetLinkJob(Driver driver)
        {
            string output = GetOutput(driver);
            string options = $"-shared -Bsymbolic -Ttext-segment=0 -soname {Path.GetFileName(output)} --version-script \"{DriverVersion}\" {LoadOptions} ";
            return GetLinkJob(driver.Name, output, LinkerScript, options, driver.Objects, "");
        }

        /// <summary>
        /// The kernel has no symbols, because it is only its code and data. The same once more as an ELF file has them: for finding the function of an address.
        /// </summary>
        private Job GetSymbolsJob(BuildTarget kernel)
        {
            string output = Path.Combine(_systemDirectory, KernelSymbols);
            return GetLinkJob(Path.GetFileName(output), output, Path.Combine(kernel.SourceDirectory, "link.ld"), "--oformat elf64-x86-64 --strip-debug ", kernel.Objects, "");
        }

        private Job GetLinkJob(BuildTarget target)
        {
            if (target.IsKernel)
            {
                return GetLinkJob(target.Name, GetOutput(target), Path.Combine(target.SourceDirectory, "link.ld"), "", target.Objects, "");
            }
            return GetSharedLinkJob(target.Name, GetOutput(target), "-e start" + target.LinkerOptions, target.Objects, GetLibraries(target), FindSeparate(target.Libraries).Any());
        }

        /// <summary>
        /// The library uses its own functions, also when an application has one with the same name (-Bsymbolic). Its version is in a script, which is
        /// the only way to give the linker one. What it takes from an archive, like the C++ library, stays inside (--exclude-libs): applications would
        /// otherwise use that instead of their own.
        /// </summary>
        private Job GetLinkJob(Library library)
        {
            string output = GetOutput(library);
            Directory.CreateDirectory(Path.GetDirectoryName(output)!);
            string versionPath = Path.Combine(_versionsDirectory, library.Name + ".ver");
            File.WriteAllText(versionPath, $"{library.Interface} {{ global: *; }};{Environment.NewLine}");
            string options = $"-shared -Bsymbolic -Ttext-segment=0 -soname {Path.GetFileName(output)} --version-script \"{versionPath}\" --exclude-libs ALL";
            return GetSharedLinkJob(library.Name, output, options, library.Objects, library.Libraries,
                library.IsSeparate || library.NamedLibraries.Count > 0);
        }

        /// <summary>
        /// For the linker. The kernel only has to put addresses in tables and data (-z text). The file gets the names of the libraries that it really
        /// uses (--as-needed).
        /// </summary>
        private const string LoadOptions = "-z text -z now -z nocopyreloc -z noexecstack --as-needed --no-dynamic-linker --hash-style=sysv --build-id=sha1";

        /// <param name="fileSystem">Where the copies go: that of the library or of the application.</param>
        private void AddCopiedDirectories(SourcesFile file, string fileSystem)
        {
            _copiedDirectories.AddRange(file.CopiedDirectories.Select(directory => directory with { Target = Path.Combine(fileSystem, directory.Target) }));
        }

        /// <summary>Everything that a file needs must be in it or in its libraries (-z defs).</summary>
        private const string SharedOptions = "-z defs " + LoadOptions;

        /// <summary>For an application or a library.</summary>
        /// <param name="forOthers">It has code from others, which can need functions of the compiler. The linker only takes those that it uses.</param>
        private Job GetSharedLinkJob(string name, string output, string options, List<string> objects, List<Library> libraries, bool forOthers)
        {
            options += $" {SharedOptions} ";
            foreach (string common in _commonDirectories)
            {
                options += $"-rpath-link \"{Path.Combine(GetFileSystem(Path.GetDirectoryName(common)!), LibrariesDirectory)}\" ";
            }
            //Archives can need each other, so the linker looks in all of them until it finds nothing new.
            string archives = string.Concat(libraries.Where(library => library.IsArchive).Select(library => $" \"{GetOutput(library)}\""));
            string last = (archives.Length > 0 ? $" --start-group{archives} --end-group" : "")
                + string.Concat(libraries.Where(library => !library.IsArchive).Select(library => $" \"{GetOutput(library)}\"")) + (forOthers ? $" \"{_applicationTools.CompilerLibrary}\"" : "");
            return GetLinkJob(name, output, LinkerScript, options, objects.Concat(_noteObjects), last);
        }

        /// <param name="last">After the objects.</param>
        private Job GetLinkJob(string name, string output, string script, string options, IEnumerable<string> objects, string last)
        {
            var files = objects.Select(path => $"\"{Path.GetRelativePath(_objectsDirectory, path)}\"");
            return new Job
            {
                Name = name,
                Executable = _applicationTools.Linker,
                Arguments = $"{_applicationTools.LinkerOptions} {options}-T \"{script}\" -o \"{output}\" {string.Join(' ', files)}{last}",
                ArgumentsFile = Path.Combine(_objectsDirectory, Path.GetFileName(output) + ".txt"),
                Directory = _objectsDirectory,
                Output = output
            };
        }
    }
}
