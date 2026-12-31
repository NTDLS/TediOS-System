using System.Buffers.Binary;
using System.Text;

namespace FileTransfer.Cli
{
    /// <summary>
    /// What an application or library of TightOS says about versions: its own, those of the libraries that it was linked with, and the one of TightOS
    /// that it was built for. The kernel only starts an application when all of them are right, see Kernel\Libraries.md in the documentation.
    /// </summary>
    internal sealed class ElfVersions
    {
        private const uint NoteSection = 7;                 //SHT_NOTE
        private const uint DefinitionSection = 0x6FFFFFFD;  //SHT_GNU_verdef
        private const uint NeedSection = 0x6FFFFFFE;        //SHT_GNU_verneed
        private const uint VersionNote = 1;                 //ELFNOTE_VERSION, of the name "TightOS"

        private readonly byte[] _data;

        private ElfVersions(byte[] data)
        {
            _data = data;
        }

        /// <summary>The version of a library, like FORMS_62904D48C5DBDC0D. Null for an application.</summary>
        public string? Own { get; private set; }

        /// <summary>The files of the libraries that it uses, like FORMS.BXL, with the version it was linked with.</summary>
        public Dictionary<string, string> Needed { get; } = new(StringComparer.OrdinalIgnoreCase);

        /// <summary>The version of TightOS that it was built for, as TIGHTOS_VERSION() has it: Major in the upper 16 bits.</summary>
        public uint? System { get; private set; }

        /// <param name="name">For the message when the file is not a right one.</param>
        public static ElfVersions Read(byte[] data, string name)
        {
            var versions = new ElfVersions(data);
            try
            {
                versions.ReadSections();
            }
            catch (Exception ex) when (ex is ArgumentException or OverflowException or InvalidDataException)
            {
                throw new InvalidDataException($"{name} is not an application or library of TightOS.");
            }
            return versions;
        }

        private void ReadSections()
        {
            if (!_data.AsSpan(0, 5).SequenceEqual("\u007FELF\u0002"u8))
            {
                throw new InvalidDataException();
            }
            int sections = checked((int)Number64(40));
            int count = Number16(60);
            for (int i = 0; i < count; i++)
            {
                int section = sections + i * 64;
                int start = checked((int)Number64(section + 24));
                int strings = checked((int)Number64(sections + (int)Number32(section + 40) * 64 + 24));
                switch (Number32(section + 4))
                {
                    case NoteSection:
                        ReadNotes(start, start + checked((int)Number64(section + 32)));
                        break;
                    case DefinitionSection:
                        ReadDefinition(start, strings);
                        break;
                    case NeedSection:
                        ReadNeeded(start, strings);
                        break;
                }
            }
        }

        /// <summary>The first definition is the name of the file, the second one the version.</summary>
        private void ReadDefinition(int start, int strings)
        {
            int next = (int)Number32(start + 16);
            if (next != 0)
            {
                int definition = start + next;
                Own = Text(strings + (int)Number32(definition + (int)Number32(definition + 12)));
            }
        }

        private void ReadNeeded(int start, int strings)
        {
            for (int file = start; ;)
            {
                Needed[Text(strings + (int)Number32(file + 4))] = Text(strings + (int)Number32(file + (int)Number32(file + 8) + 8));
                int next = (int)Number32(file + 12);
                if (next == 0)
                {
                    return;
                }
                file += next;
            }
        }

        private void ReadNotes(int start, int end)
        {
            while (start + 12 <= end)
            {
                int nameSize = (int)Number32(start);
                int size = (int)Number32(start + 4);
                int value = start + 12 + (nameSize + 3) / 4 * 4;
                if (Number32(start + 8) == VersionNote && size == 8 && Text(start + 12) == "TightOS")
                {
                    System = Number32(value) << 16 | Number32(value + 4);
                }
                start = value + (size + 3) / 4 * 4;
            }
        }

        private ushort Number16(int offset) => BinaryPrimitives.ReadUInt16LittleEndian(_data.AsSpan(offset));

        private uint Number32(int offset) => BinaryPrimitives.ReadUInt32LittleEndian(_data.AsSpan(offset));

        private ulong Number64(int offset) => BinaryPrimitives.ReadUInt64LittleEndian(_data.AsSpan(offset));

        private string Text(int offset)
        {
            var rest = _data.AsSpan(offset);
            return Encoding.ASCII.GetString(rest[..rest.IndexOf((byte)0)]);
        }
    }
}
