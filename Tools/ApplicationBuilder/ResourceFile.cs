using System.Text;

namespace ApplicationBuilder
{
    /// <summary>
    /// Resources.yaml: what is compiled into an application or a library besides its code. Generate makes Resources.h and Resources.cpp next to it. The same as
    /// Source\Common\FormFiles\ResourceFile.cpp, which describes it: a change of one belongs in the other too.
    /// </summary>
    internal sealed class ResourceFile
    {
        public const string FileName = Name + ".yaml";
        public const string Name = "Resources";

        private const string Images = "images";
        private const string Files = "files";
        private const string Strings = "strings";
        private static readonly string[] s_kinds = [Images, Files, Strings];

        private sealed record Item(string Kind, string Name, string Value, int Line);

        private readonly string _path;
        private readonly List<string> _icons = [];
        private readonly List<Item> _items = [];
        private int _iconLine;

        public ResourceFile(string path)
        {
            _path = path;
            foreach (var part in YamlReader.Read(CodeFile.Read(path)).Children)
            {
                if (part.Name == "icon")
                {
                    _iconLine = part.Line;
                    var icons = part.Kind == YamlKind.Value ? (part.Text == null ? [] : [part]) : part.Children;
                    _icons.AddRange(icons.Select(icon => (icon.Text ?? "").Replace('/', '\\')));
                    continue;
                }
                bool isKnown = s_kinds.Contains(part.Name);
                if (!isKnown || part.Kind == YamlKind.List || !string.IsNullOrEmpty(part.Text))
                {
                    throw new CodeException(isKnown ? $"\"{part.Name}\" needs names below it, like \"Open: ...\"."
                        : $"There is no \"{part.Name}\" here, only icon, images, files and strings.", part.Line);
                }
                foreach (var item in part.Children)
                {
                    string value = item.Kind == YamlKind.Value ? item.Text ?? "" : throw new CodeException($"{item.Name} needs one text.", item.Line);
                    _items.Add(new Item(part.Name, item.Name, part.Name == Strings ? value : value.Replace('/', '\\'), item.Line));
                }
            }
        }

        public bool HasImage(string name)
        {
            return _items.Exists(item => item.Kind == Images && item.Name == name);
        }

        private string FullPath(string relative)
        {
            return Path.GetFullPath(relative, Path.GetDirectoryName(_path)!);
        }

        private void Check()
        {
            foreach (string icon in _icons)
            {
                string full = FullPath(icon);
                bool isPng = Path.GetExtension(full).Equals(".png", StringComparison.OrdinalIgnoreCase);
                if (!isPng || !File.Exists(full))
                {
                    throw new CodeException(isPng ? $"{full} was not found." : $"The icon must be a .png file: {full}", _iconLine);
                }
            }
            var names = new HashSet<string>();
            foreach (var item in _items)
            {
                if (!CodeFile.IsName(item.Name))
                {
                    throw new CodeException($"\"{item.Name}\" can not be a name in C++: use letters, digits and _, start with a letter, and no word of the language.", item.Line);
                }
                if (!names.Add(item.Name))
                {
                    throw new CodeException($"{item.Name} is there twice. Images, files and strings share their names.", item.Line);
                }
                if (item.Kind != Strings && (item.Value.Length == 0 || !File.Exists(FullPath(item.Value))))
                {
                    throw new CodeException(item.Value.Length == 0 ? $"{item.Name} needs a file." : $"{item.Name}: {FullPath(item.Value)} was not found.", item.Line);
                }
            }
        }

        public void Generate()
        {
            Check();
            const string line = CodeFile.Line;
            const string note = $"/*\r\n    Made from {FileName}: do not change it here. See Documentation/Guide/Resources.md.\r\n*/\r\n";
            var header = new StringBuilder($"{line}#ifndef _RESOURCES_H_\r\n#define _RESOURCES_H_\r\n{line}{note}{line}\r\n"
                + $"#include \"Common/Imaging/Resource.h\"\r\n\r\n{line}\r\n"
                + "//Only for the file that they are compiled into: a library can have others with the same names.\r\n"
                + "namespace Resources __attribute__((visibility(\"hidden\"))) {\r\n");
            var source = new StringBuilder($"{line}{note}{line}\r\n#include \"{Name}.h\"\r\n\r\n{CodeFile.EmbedPragmas}\r\n{line}\r\n");
            foreach (var item in _items)
            {
                if (item.Kind == Strings)
                {
                    header.Append($"\textern const char {item.Name}[];\r\n");
                    source.Append($"const char Resources::{item.Name}[] = {CodeFile.Quote(item.Value)};\r\n\r\n");
                    continue;
                }
                string data = "gData" + item.Name;
                header.Append($"\textern Resource {item.Name};\t//{item.Value.Replace('\\', '/')}\r\n");
                source.Append(CodeFile.Embedded(data, item.Value))
                    .Append($"Resource Resources::{item.Name} = {CodeFile.ResourceValue(data)};\r\n\r\n");
            }
            header.Append($"}}\r\n\r\n{line}#endif\r\n");
            AddIcons(source);
            source.Append(line);
            CodeFile.Write(Path.ChangeExtension(_path, ".h"), header.ToString());
            CodeFile.Write(Path.ChangeExtension(_path, ".cpp"), source.ToString());
        }

        private void AddIcons(StringBuilder source)
        {
            if (_icons.Count > 0)
            {
                source.Append(CodeFile.Line + "//The icon of the application, see Imaging/ApplicationIcon.h. The end of the name of the section is for the assembler:"
                    + " it is not loaded into memory.\r\n\r\n#define ICON_SECTION\t__attribute__((section(\".tedios.icon,\\\"\\\",@progbits#\"), used, aligned(8)))\r\n\r\n");
            }
            foreach (var (icon, index) in _icons.Select((icon, index) => (icon, index)))
            {
                string embed = CodeFile.EmbedLine(icon);
                source.Append($"static const struct {{\r\n\tunsigned int uBytes;\r\n\tunsigned char Data[sizeof((const unsigned char []) {{\r\n{embed}\r\n\t}})];\r\n}} "
                    + $"gIcon{index} ICON_SECTION = {{ sizeof(gIcon{index}.Data), {{\r\n{embed}\r\n}} }};\r\n\r\n");
            }
        }
    }
}
