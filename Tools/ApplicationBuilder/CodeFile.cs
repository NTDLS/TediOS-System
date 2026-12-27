using System.Text;

namespace ApplicationBuilder
{
    /// <summary>
    /// What Resources.yaml and the forms have in common when C++ is made from them. The same as Source\Common\FormFiles\CodeFile.cpp, always for the build
    /// of TediOS itself. The characters are the bytes of the files.
    /// </summary>
    internal static class CodeFile
    {
        public const string Line = "////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////\r\n";

        /// <summary>For Embedded(): before the first one.</summary>
        public const string EmbedPragmas = "#pragma GCC diagnostic ignored \"-Wpedantic\"\r\n"
            + "#pragma GCC diagnostic ignored \"-Wc++26-extensions\"\t//#embed is one, but gcc has it in all versions of C++.\r\n";

        //What C++ has already, and the headers of what is made.
        private static readonly HashSet<string> s_keywords = [.. ("alignas alignof and and_eq asm auto bitand bitor bool break case catch char char16_t char32_t "
            + "char8_t class co_await co_return co_yield compl concept const const_cast consteval constexpr constinit continue decltype default delete do double "
            + "dynamic_cast else enum explicit export extern false float for friend goto if inline int long mutable namespace new noexcept not not_eq nullptr "
            + "operator or or_eq private protected public register reinterpret_cast requires return short signed sizeof static static_assert static_cast struct "
            + "switch template this thread_local throw true try typedef typeid typename union unsigned using virtual void volatile wchar_t while xor xor_eq NULL "
            + "Resource").Split(' ')];

        public static string Read(string path)
        {
            return Encoding.Latin1.GetString(File.ReadAllBytes(path));
        }

        /// <summary>Not when it has this text already: then nothing that uses it is compiled again.</summary>
        public static void Write(string path, string text)
        {
            byte[] data = Encoding.Latin1.GetBytes(text);
            if (!File.Exists(path) || !data.AsSpan().SequenceEqual(File.ReadAllBytes(path)))
            {
                File.WriteAllBytes(path, data);
            }
        }

        /// <summary>In quotes, as C++ reads it, where "??" can start a trigraph.</summary>
        public static string Quote(string text)
        {
            var result = new StringBuilder("\"");
            foreach (char character in text)
            {
                result.Append(character switch
                {
                    '"' => "\\\"",
                    '\\' => @"\\",
                    '\n' => "\\n",
                    '\r' => "\\r",
                    '\t' => "\\t",
                    '?' when result[^1] == '?' => "\\?",
                    _ => character.ToString()
                });
            }
            return result.Append('"').ToString();
        }

        private static bool IsLetter(char character)
        {
            return char.IsAsciiLetter(character) || character == '_';
        }

        /// <summary>One that C++ can have.</summary>
        public static bool IsName(string text)
        {
            return text.Length > 0 && IsLetter(text[0]) && text.All(character => IsLetter(character) || char.IsAsciiDigit(character)) && !s_keywords.Contains(text);
        }

        /// <param name="from">Its path from the source, like Pictures\Cards.png.</param>
        public static string EmbedLine(string from)
        {
            return $"#embed \"{from.Replace('\\', '/')}\"";
        }

        /// <summary>An array with the bytes of a file, and a 0 after them.</summary>
        public static string Embedded(string name, string from)
        {
            return $"static const unsigned char {name}[] = {{\r\n{EmbedLine(from)} suffix(, 0) if_empty(0)\r\n}};\r\n";
        }

        /// <summary>What a Resource with that array is.</summary>
        public static string ResourceValue(string data)
        {
            return $"{{ {data}, sizeof({data}) - 1, 0, false }}";
        }
    }
}
