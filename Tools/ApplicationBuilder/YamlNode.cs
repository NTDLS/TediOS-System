namespace ApplicationBuilder
{
    internal enum YamlKind
    {
        /// <summary>A text, or nothing: Text is null then.</summary>
        Value,

        /// <summary>Children with names.</summary>
        Object,

        /// <summary>Children without names.</summary>
        List
    }

    /// <summary>A value in a yaml file, with the line that it is on.</summary>
    internal sealed class YamlNode
    {
        public string Name { get; init; } = "";

        public string? Text { get; set; }

        public YamlKind Kind { get; set; }

        /// <summary>From 1. 0 for the document.</summary>
        public int Line { get; init; }

        public List<YamlNode> Children { get; } = [];

        /// <summary>The first one with that name.</summary>
        public YamlNode? Child(string name)
        {
            return Children.Find(child => child.Name == name);
        }
    }

    /// <summary>The build stops, with the line of the mistake in a Resources.yaml or .form.</summary>
    internal sealed class CodeException : Exception
    {
        /// <param name="message">A whole sentence.</param>
        /// <param name="line">0 when it has none.</param>
        public CodeException(string message, int line)
            : base(message)
        {
            Line = line;
        }

        public int Line { get; }
    }
}
