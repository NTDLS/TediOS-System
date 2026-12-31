using System.Security.Cryptography;
using FileTransfer.Protocol;

namespace FileTransfer.Cli
{
    /// <summary>update: brings the FileSystem of a repository to a TightOS that is running.</summary>
    internal sealed partial class Commands
    {
        private const string LibrariesDirectory = @"System\Libraries";

        private static readonly string[] ApplicationDirectories = ["Apps", "Services"];

        /// <summary>What "install" replaces too. All else on the disk belongs to the user.</summary>
        private static readonly string[] ReplacedDirectories = ["System", "Development", "Documentation"];

        /// <summary>Copies what is not there or not the same, but nothing at all when an application could not start there.</summary>
        private async Task UpdateAsync(CommandLine line)
        {
            string local = Path.GetFullPath(line.Arguments[0]);
            string disk = RemotePaths.Normalize(line.Arguments.Count > 1 ? line.Arguments[1] : @"C:\");
            if (!Directory.Exists(local))
            {
                throw new DirectoryNotFoundException($"{local} is not a directory.");
            }
            var files = Directory.EnumerateFiles(local, "*", SearchOption.AllDirectories).Select(path => Path.GetRelativePath(local, path))
                .Order(StringComparer.OrdinalIgnoreCase).ToList();

            var problems = await FindWrongVersionsAsync(local, files, disk);
            foreach (string problem in problems)
            {
                _output.Error(problem);
            }
            if (problems.Count > 0 && !line.Force)
            {
                throw new IOException("Nothing was copied, because it could not start there. Install TightOS there from the new image first, or copy it anyway with --force.");
            }

            int copied = 0;
            int kept = 0;
            foreach (string file in files)
            {
                string from = Path.Combine(local, file);
                string to = RemotePath.Combine(disk, file);
                var existing = await _connection.TryGetInfoAsync(to, _cancel);
                if (existing != null && await IsSameAsync(from, to, existing))
                {
                    continue;
                }
                if (existing != null && !line.Replace && !IsReplaced(file))
                {
                    _output.Info($"Kept {to}, which is not the same: -y replaces it");
                    kept++;
                    continue;
                }
                await MakeDirectoryAsync(RemotePath.GetParent(to));
                await UploadAsync(from, to, existing != null, line.Verify);
                copied++;
            }
            _output.Info($"{Format.Count(copied, "file")} copied, {files.Count - copied - kept} the same already{(kept > 0 ? $", {kept} kept" : "")}");
        }

        /// <summary>
        /// Compares what the applications and libraries were linked with to what is on TightOS, or what comes along with them. Returns a message for
        /// each difference.
        /// </summary>
        private async Task<List<string>> FindWrongVersionsAsync(string local, List<string> files, string disk)
        {
            var problems = new List<string>();
            var libraries = new Dictionary<string, string?>(StringComparer.OrdinalIgnoreCase);
            foreach (string file in files.Where(file => Path.GetExtension(file).ToLowerInvariant() is ".bxl"))
            {
                libraries[file] = ReadLocal(local, file).Own;
            }

            uint system = (await _connection.GetSystemAsync(_cancel)).SystemVersion;
            foreach (string file in files.Where(file => Path.GetExtension(file).ToLowerInvariant() is ".bxe" or ".bxl"))
            {
                var versions = ReadLocal(local, file);
                //The same Major version, and at most the Minor version of the system.
                if (versions.System is uint needed && (needed >> 16 != system >> 16 || needed > system))
                {
                    problems.Add($"{file} needs TightOS {needed >> 16}.{needed & 0xFFFF}, and there is {system >> 16}.{system & 0xFFFF}.");
                }
                foreach (var (library, version) in versions.Needed)
                {
                    //Like the kernel: next to the application first.
                    string? there = await FindVersionAsync(Path.Combine(Path.GetDirectoryName(file)!, library), disk, libraries)
                        ?? await FindVersionAsync(Path.Combine(LibrariesDirectory, library), disk, libraries);
                    if (there != version)
                    {
                        problems.Add(there == null ? $"{file} needs {library}, which is not on TightOS." : $"{file} needs another version of {library} than the one on TightOS.");
                    }
                }
            }
            return problems;
        }

        /// <summary>The version of a library in the update or else on TightOS. Null if it is in neither.</summary>
        /// <param name="known">Those that were looked up already, also the ones that are not there.</param>
        private async Task<string?> FindVersionAsync(string file, string disk, Dictionary<string, string?> known)
        {
            if (!known.TryGetValue(file, out string? version))
            {
                string path = RemotePath.Combine(disk, file);
                if (await _connection.TryGetInfoAsync(path, _cancel) != null)
                {
                    using var data = new MemoryStream();
                    await WithPath(path, () => _connection.DownloadAsync(path, data, null, _cancel));
                    version = ElfVersions.Read(data.ToArray(), path).Own;
                }
                known[file] = version;
            }
            return version;
        }

        /// <summary>Of Apps and Services, only the applications: the other files there are their settings and what they come with.</summary>
        private static bool IsReplaced(string file)
        {
            string directory = file.Split('\\')[0];
            return ApplicationDirectories.Contains(directory, StringComparer.OrdinalIgnoreCase)
                ? Path.GetExtension(file).Equals(".bxe", StringComparison.OrdinalIgnoreCase)
                : ReplacedDirectories.Contains(directory, StringComparer.OrdinalIgnoreCase);
        }

        private static ElfVersions ReadLocal(string local, string file)
        {
            string path = Path.Combine(local, file);
            return ElfVersions.Read(File.ReadAllBytes(path), path);
        }

        private async Task<bool> IsSameAsync(string local, string remote, RemoteEntry existing)
        {
            if (existing.IsDirectory || existing.Size != new FileInfo(local).Length)
            {
                return false;
            }
            byte[] there = await WithPath(remote, () => _connection.HashAsync(remote, _cancel));
            await using var file = File.OpenRead(local);
            byte[] here = await SHA1.HashDataAsync(file, _cancel);
            return here.AsSpan().SequenceEqual(there);
        }
    }
}
