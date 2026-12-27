using System.Text;

namespace ApplicationBuilder
{
    /// <summary>
    /// Reads the part of yaml that TediOS reads, exactly like Source\Common\Text\Yaml.cpp: mappings and sequences by their indent, values plain or in
    /// quotes, text after | or >, [a, b] and {a: 1} on one line, and comments. The characters are the bytes of the file.
    /// </summary>
    internal sealed class YamlReader
    {
        private const int MaxDepth = 64;
        private const string SyntaxError = "The text is not written right.";
        private const string UnsupportedError = "It uses something that TediOS does not read.";
        private const string DepthError = "It is nested too deep.";

        private sealed class Line
        {
            /// <summary>All of it, without the line break.</summary>
            public required string Raw { get; init; }

            /// <summary>Where the text starts. After "- " it is the place of what follows it.</summary>
            public int Start { get; set; }

            /// <summary>Before a comment and the spaces at the end.</summary>
            public required int End { get; init; }

            public required int Number { get; init; }

            /// <summary>In the spaces at the start.</summary>
            public required bool HasTab { get; init; }

            public bool IsBlank => End == Start;

            public bool IsDash => Start < End && Raw[Start] == '-' && (Start + 1 == End || IsSpace(Raw[Start + 1]));

            /// <summary>--- or ... at the start of the line, alone or before a comment.</summary>
            public bool IsMarker(string marker)
            {
                return Raw.StartsWith(marker, StringComparison.Ordinal) && (Raw.Length == marker.Length || IsSpace(Raw[marker.Length]));
            }
        }

        private readonly List<Line> _lines;
        private int _count;
        private int _at;

        private YamlReader(string text)
        {
            _lines = text.Split('\n').Select((line, index) => ReadLine(line.EndsWith('\r') ? line[..^1] : line, index + 1)).ToList();
            _count = _lines.Count;
        }

        /// <summary>The document, whose children are what the file has at its start.</summary>
        public static YamlNode Read(string text)
        {
            return new YamlReader(text).ReadDocument();
        }

        private static bool IsSpace(char character)
        {
            return character is ' ' or '\t';
        }

        private static Line ReadLine(string text, int number)
        {
            int start = 0;
            while (start < text.Length && IsSpace(text[start]))
            {
                start++;
            }
            int end = FindComment(text, start);
            while (end > start && IsSpace(text[end - 1]))
            {
                end--;
            }
            return new Line { Raw = text, Start = start, End = end, Number = number, HasTab = text[..start].Contains('\t') };
        }

        /// <summary>A # after a space or at the start, outside of quotes. Or the end of the line.</summary>
        private static int FindComment(string text, int start)
        {
            char quote = '\0';
            for (int index = start; index < text.Length; index++)
            {
                char character = text[index];
                char before = index == start ? ' ' : text[index - 1];
                if (quote == '"')
                {
                    if (character == '\\' && index + 1 < text.Length)
                    {
                        index++;
                    }
                    else if (character == '"')
                    {
                        quote = '\0';
                    }
                }
                else if (quote == '\'')
                {
                    if (character == '\'' && index + 1 < text.Length && text[index + 1] == '\'')
                    {
                        index++;
                    }
                    else if (character == '\'')
                    {
                        quote = '\0';
                    }
                }
                else if (character is '"' or '\'' && (IsSpace(before) || before is '[' or '{' or ',' or ':'))
                {
                    quote = character;
                }
                else if (character == '#' && IsSpace(before))
                {
                    return index;
                }
            }
            return text.Length;
        }

        /// <summary>The : of "key: value", or -1 when it is not one.</summary>
        private static int FindColon(string text, int start, int end)
        {
            int index = start;
            if (index < end && text[index] is '[' or '{')
            {
                return -1;
            }
            if (index < end && text[index] is '"' or '\'')
            {
                char quote = text[index++];
                while (index < end)
                {
                    if ((quote == '"' && text[index] == '\\' && index + 1 < end) || (quote == '\'' && text[index] == '\'' && index + 1 < end && text[index + 1] == '\''))
                    {
                        index++;
                    }
                    else if (text[index] == quote)
                    {
                        break;
                    }
                    index++;
                }
            }
            for (; index < end; index++)
            {
                if (text[index] == ':' && (index + 1 == end || IsSpace(text[index + 1])))
                {
                    return index;
                }
            }
            return -1;
        }

        private CodeException Error(string message)
        {
            return new CodeException(message, _at < _count ? _lines[_at].Number : _count);
        }

        private bool MoveToText()
        {
            while (_at < _count && _lines[_at].IsBlank)
            {
                _at++;
            }
            return _at < _count;
        }

        private YamlNode ReadDocument()
        {
            //Directives (%YAML) before ---, and where the document ends: the next --- or ...
            int first = _lines.FindIndex(line => line.IsMarker("---") || (!line.IsBlank && line.Raw[line.Start] != '%'));
            int start = first >= 0 && _lines[first].IsMarker("---") ? first + 1 : 0;
            int last = _lines.FindIndex(start, line => line.IsMarker("---") || line.IsMarker("..."));
            _count = last >= 0 ? last : _count;
            if (start > 0 && _lines[start - 1].End > 3)
            {
                throw new CodeException(UnsupportedError, start);
            }
            _at = start;
            var document = new YamlNode();
            if (!MoveToText())
            {
                return document;
            }
            var line = _lines[_at];
            if (line.IsDash || FindColon(line.Raw, line.Start, line.End) >= 0)
            {
                ReadBlock(document, 1);
            }
            else if (line.Raw[line.Start] is '[' or '{')
            {
                int at = line.Start;
                document = ReadFlow("", line, ref at, 1);
                if (at != line.End)
                {
                    throw Error(SyntaxError);
                }
                _at++;
            }
            else
            {
                document.Children.Add(ReadInline("", line.Start, -1, 1));
            }
            return MoveToText() ? throw Error(SyntaxError) : document;
        }

        /// <summary>A mapping or a sequence, from the current line, which is not blank.</summary>
        private void ReadBlock(YamlNode node, int depth)
        {
            if (depth > MaxDepth)
            {
                throw Error(DepthError);
            }
            int indent = _lines[_at].Start;
            if (_lines[_at].IsDash)
            {
                node.Kind = YamlKind.List;
                while (MoveToText() && _lines[_at].Start >= indent && _lines[_at].IsDash)
                {
                    node.Children.Add(ReadItem(indent, depth));
                }
                return;
            }
            node.Kind = YamlKind.Object;
            while (MoveToText() && _lines[_at].Start >= indent)
            {
                var line = _lines[_at];
                int colon = FindColon(line.Raw, line.Start, line.End);
                if (line.HasTab || line.Start != indent || colon < 0)
                {
                    throw Error(SyntaxError);
                }
                string key = ReadKey(line.Raw, line.Start, colon);
                int rest = SkipSpaces(line.Raw, colon + 1, line.End);
                node.Children.Add(rest == line.End ? ReadBelow(key, indent, true, depth) : ReadInline(key, rest, indent, depth + 1));
            }
        }

        /// <summary>What comes after "- ".</summary>
        private YamlNode ReadItem(int indent, int depth)
        {
            var line = _lines[_at];
            if (line.HasTab || line.Start != indent)
            {
                throw Error(SyntaxError);
            }
            int rest = SkipSpaces(line.Raw, line.Start + 1, line.End);
            if (rest == line.End)
            {
                return ReadBelow("", indent, false, depth);
            }
            bool isDash = line.Raw[rest] == '-' && (rest + 1 == line.End || IsSpace(line.Raw[rest + 1]));
            if (!isDash && FindColon(line.Raw, rest, line.End) < 0)
            {
                return ReadInline("", rest, indent, depth + 1);
            }
            //"- - a" or "- key: value": the rest of the line starts a block at its own column.
            line.Start = rest;
            var item = new YamlNode { Line = line.Number };
            ReadBlock(item, depth + 1);
            return item;
        }

        private static int SkipSpaces(string text, int start, int end)
        {
            while (start < end && IsSpace(text[start]))
            {
                start++;
            }
            return start;
        }

        /// <summary>
        /// The value of a key or an item, from the line after it: indented more, or a sequence at the same indent after a key. Nothing there is null.
        /// </summary>
        private YamlNode ReadBelow(string name, int indent, bool isKey, int depth)
        {
            int number = _lines[_at].Number;
            _at++;
            if (!MoveToText() || (_lines[_at].Start <= indent && !(isKey && _lines[_at].Start == indent && _lines[_at].IsDash)))
            {
                return new YamlNode { Name = name, Line = number };
            }
            var line = _lines[_at];
            if (line.HasTab)
            {
                throw Error(SyntaxError);
            }
            if (!line.IsDash && FindColon(line.Raw, line.Start, line.End) < 0)
            {
                return ReadInline(name, line.Start, indent, depth + 1, number);
            }
            var node = new YamlNode { Name = name, Line = number };
            ReadBlock(node, depth + 1);
            return node;
        }

        /// <summary>The value from start to the end of the current line. Moves past what it reads.</summary>
        private YamlNode ReadInline(string name, int start, int parentIndent, int depth, int number = 0)
        {
            var line = _lines[_at];
            number = number == 0 ? line.Number : number;
            char first = start < line.End ? line.Raw[start] : '\0';
            if (first is '|' or '>')
            {
                return new YamlNode { Name = name, Line = number, Text = ReadBlockText(line.Raw[start..line.End], parentIndent) };
            }
            int at = start;
            YamlNode node;
            if (first is '[' or '{')
            {
                node = ReadFlow(name, line, ref at, depth, number);
            }
            else if (first is '"' or '\'')
            {
                node = new YamlNode { Name = name, Line = number, Text = ReadQuoted(line.Raw, ref at, line.End) };
            }
            else
            {
                node = new YamlNode { Name = name, Line = number, Text = ReadPlain(line.Raw[start..line.End]) };
                at = line.End;
            }
            if (at != line.End)
            {
                throw Error(SyntaxError);
            }
            _at++;
            return node;
        }

        /// <summary>Without the spaces around it. ~ and null have no text.</summary>
        private string? ReadPlain(string text)
        {
            text = text.Trim(' ', '\t');
            if (text is "" or "~" or "null" or "Null" or "NULL")
            {
                return null;
            }
            return text[0] is '&' or '*' or '!' ? throw Error(UnsupportedError) : text;
        }

        private string ReadKey(string text, int start, int end)
        {
            start = SkipSpaces(text, start, end);
            string key = text[start..end].TrimEnd(' ', '\t');
            if (key.Length > 0 && key[0] is '"' or '\'')
            {
                int at = 0;
                string value = ReadQuoted(key, ref at, key.Length);
                return at == key.Length ? value : throw Error(SyntaxError);
            }
            return key.Length > 0 && key[0] is '?' or '&' or '*' or '!' ? throw Error(UnsupportedError) : key;
        }

        /// <summary>Moves past the closing quote.</summary>
        private string ReadQuoted(string text, ref int at, int end)
        {
            var value = new StringBuilder();
            char quote = text[at++];
            while (true)
            {
                if (at >= end)
                {
                    throw Error(UnsupportedError); //Quotes over more lines.
                }
                char character = text[at++];
                if (character == quote)
                {
                    if (quote == '\'' && at < end && text[at] == '\'')
                    {
                        at++;
                    }
                    else
                    {
                        return value.ToString();
                    }
                }
                else if (character == '\\' && quote == '"')
                {
                    value.Append(ReadEscape(text, ref at, end));
                    continue;
                }
                value.Append(character);
            }
        }

        private string ReadEscape(string text, ref int at, int end)
        {
            if (at >= end)
            {
                throw Error(SyntaxError);
            }
            char character = text[at++];
            int digits = character switch { 'x' => 2, 'u' => 4, 'U' => 8, _ => 0 };
            if (digits == 0)
            {
                const string names = "0abtnvfre \"/\\";
                const string values = "\0\a\b\t\n\v\f\r\u001B \"/\\";
                int index = names.IndexOf(character);
                return index >= 0 ? values[index].ToString() : throw Error(SyntaxError);
            }
            if (at + digits > end || !text.AsSpan(at, digits).ToString().All(char.IsAsciiHexDigit))
            {
                throw Error(SyntaxError);
            }
            uint code = Convert.ToUInt32(text.Substring(at, digits), 16);
            at += digits;
            return code > 0x10FFFF ? throw Error(SyntaxError) : Encoding.Latin1.GetString(Encoding.UTF8.GetBytes(char.ConvertFromUtf32((int)code)));
        }

        /// <summary>[...] or {...}, moves past it.</summary>
        private YamlNode ReadFlow(string name, Line line, ref int at, int depth, int number = 0)
        {
            if (depth > MaxDepth)
            {
                throw Error(DepthError);
            }
            string text = line.Raw;
            bool isObject = text[at] == '{';
            char close = isObject ? '}' : ']';
            var node = new YamlNode { Name = name, Line = number == 0 ? line.Number : number, Kind = isObject ? YamlKind.Object : YamlKind.List };
            at++;
            while (true)
            {
                at = SkipSpaces(text, at, line.End);
                if (at >= line.End)
                {
                    throw Error(UnsupportedError); //Brackets over more lines.
                }
                if (text[at] == close)
                {
                    at++;
                    return node;
                }
                string key = isObject ? ReadFlowKey(line, ref at, close) : "";
                char first = at < line.End ? text[at] : '\0';
                if (first is '[' or '{')
                {
                    node.Children.Add(ReadFlow(key, line, ref at, depth + 1));
                }
                else if (first is '"' or '\'')
                {
                    node.Children.Add(new YamlNode { Name = key, Line = line.Number, Text = ReadQuoted(text, ref at, line.End) });
                }
                else
                {
                    int start = at;
                    while (at < line.End && text[at] != ',' && text[at] != close)
                    {
                        at++;
                    }
                    node.Children.Add(new YamlNode { Name = key, Line = line.Number, Text = ReadPlain(text[start..at]) });
                }
                at = SkipSpaces(text, at, line.End);
                if (at >= line.End)
                {
                    throw Error(UnsupportedError);
                }
                if (text[at] == ',')
                {
                    at++;
                }
                else if (text[at] != close)
                {
                    throw Error(SyntaxError);
                }
            }
        }

        /// <summary>The key of {key: value}, and past the colon.</summary>
        private string ReadFlowKey(Line line, ref int at, char close)
        {
            string text = line.Raw;
            string key;
            if (text[at] is '"' or '\'')
            {
                key = ReadQuoted(text, ref at, line.End);
            }
            else
            {
                int start = at;
                while (at < line.End && text[at] != ':' && text[at] != ',' && text[at] != close)
                {
                    at++;
                }
                key = ReadKey(text, start, at);
            }
            at = SkipSpaces(text, at, line.End);
            if (at < line.End && text[at] == ':')
            {
                at = SkipSpaces(text, at + 1, line.End);
            }
            return key;
        }

        /// <summary>The lines after | or > that are indented more than parentIndent.</summary>
        private string ReadBlockText(string header, int parentIndent)
        {
            bool isFolded = header[0] == '>';
            string chomp = header[1..];
            if (chomp is not ("" or "-" or "+"))
            {
                throw Error(UnsupportedError);
            }
            int first = ++_at;
            int last = first;   //After the last line with text.
            int indent = 0;
            for (; _at < _count; _at++)
            {
                var line = _lines[_at];
                int start = line.Raw.Length - line.Raw.TrimStart(' ', '\t').Length;
                if (start == line.Raw.Length)
                {
                    continue;
                }
                if (start < indent || (indent == 0 && start <= parentIndent))
                {
                    break;
                }
                indent = indent == 0 ? start : indent;
                if (line.HasTab)
                {
                    throw Error(SyntaxError);
                }
                last = _at + 1;
            }
            _at = chomp == "+" ? _at : last;

            var text = new StringBuilder();
            bool isAfterText = false;
            for (int index = first; index < last; index++)
            {
                string raw = _lines[index].Raw;
                bool isEmpty = raw.Trim(' ', '\t').Length == 0;
                string line = isEmpty ? "" : raw[indent..];
                if (!isFolded)
                {
                    text.Append(line).Append('\n');
                }
                else if (isEmpty)
                {
                    text.Append('\n');
                    isAfterText = false;
                }
                else
                {
                    //A line indented more than the others keeps its line breaks.
                    bool isMore = IsSpace(line[0]);
                    text.Append(isAfterText ? (isMore ? "\n" : " ") : "").Append(line).Append(isMore ? "\n" : "");
                    isAfterText = !isMore;
                }
            }
            string value = text.ToString().TrimEnd('\n');
            value += value.Length > 0 && chomp != "-" ? "\n" : "";
            return value + new string('\n', chomp == "+" ? _at - last : 0);
        }
    }
}
