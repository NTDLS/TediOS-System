namespace ApplicationBuilder
{
    /// <summary>A property with its value, or an event with the function that handles it.</summary>
    /// <param name="Value">What the file has in [ ] is separated by ", ", but the texts of PropertyKind.Lines by a line break.</param>
    internal sealed record FormProperty(string Name, string Value, int Line);

    /// <summary>The form, one of its controls, or a part of a control, like an item of a menu.</summary>
    internal sealed class FormItem
    {
        public string Name { get; init; } = "";

        /// <summary>Empty for the form.</summary>
        public string Type { get; set; } = "";

        /// <summary>The type is one of ControlTypes.FindPart().</summary>
        public bool IsPart { get; init; }

        /// <summary>The header of a control that is not one of the Forms library, or of the base.</summary>
        public string Include { get; set; } = "";

        /// <summary>Only of the form: the class that it inherits from.</summary>
        public string Base { get; set; } = "Form";

        public List<FormProperty> Properties { get; } = [];

        /// <summary>The controls on it in the order of Tab, or its parts.</summary>
        public List<FormItem> Children { get; } = [];

        public int Line { get; init; }

        public ControlType ControlType => Type.Length == 0 ? ControlTypes.Form : (IsPart ? ControlTypes.FindPart(Type) : ControlTypes.Find(Type)) ?? ControlTypes.Custom;

        public FormProperty? Find(string property)
        {
            return Properties.Find(item => item.Name == property);
        }

        public bool Has(string property)
        {
            return Find(property) != null;
        }

        /// <summary>Empty if it is not set.</summary>
        public string Value(string property)
        {
            return Find(property)?.Value ?? "";
        }

        /// <summary>The form gives it its place, like the main menu. A ToolBar without a Location and Size is below that.</summary>
        public bool IsDocked => ControlType.IsVisible && ControlType != ControlTypes.Form
            && (ControlTypes.FindProperty(ControlType, "Location") == null || (Type == "ToolBar" && !Has("Location") && !Has("Size")));

        public IEnumerable<FormItem> Descendants()
        {
            return Children.SelectMany(child => child.Descendants().Prepend(child));
        }
    }

    /// <summary>
    /// Reads a .form, see Source\Common\FormFiles\FormFile.h. The same as there, without what only the designer needs. FormGenerator makes the code.
    /// </summary>
    internal static class FormFile
    {
        public const string Extension = ".form";

        private const string TypeWord = "Type";
        private const string IncludeWord = "Include";
        private const string ControlsWord = "Controls";

        public static FormItem Read(string path)
        {
            var form = new FormItem();
            var root = YamlReader.Read(CodeFile.Read(path));
            if (root.Kind != YamlKind.Object && root.Children.Count > 0)
            {
                throw new CodeException("A form needs properties, like \"Text: Hello\".", 1);
            }
            ReadItem(root, form);
            return form;
        }

        /// <summary>It has names below it, or nothing.</summary>
        private static bool HasNames(YamlNode node)
        {
            return node.Kind == YamlKind.Object || node is { Kind: YamlKind.Value, Text: null };
        }

        private static void ReadControls(YamlNode controls, FormItem parent)
        {
            if (!HasNames(controls))
            {
                throw new CodeException($"{ControlsWord} needs the names of the controls below it, like \"OkButton:\".", controls.Line);
            }
            foreach (var node in controls.Children)
            {
                if (node.Kind != YamlKind.Object || node.Child(TypeWord) is not { Text: { } name } type)
                {
                    throw new CodeException($"{node.Name} needs a type below it, like \"{TypeWord}: Button\".", node.Line);
                }
                if (ControlTypes.Find(name) == null && node.Child(IncludeWord) == null)
                {
                    throw new CodeException($"There is no control {name}. One of your own also needs its header: \"{IncludeWord}: {name}.h\".", type.Line);
                }
                if (!CodeFile.IsName(name))
                {
                    throw new CodeException($"\"{name}\" can not be the name of a class.", type.Line);
                }
                var item = new FormItem { Name = node.Name, Type = name, Line = node.Line };
                ReadItem(node, item);
                parent.Children.Add(item);
            }
        }

        /// <summary>The items of a menu, and so on.</summary>
        private static void ReadParts(YamlNode parts, FormItem owner)
        {
            var ownerType = owner.ControlType;
            if (!HasNames(parts))
            {
                throw new CodeException($"{ownerType.Parts} needs names below it, each one with its properties, like \"First:\".", parts.Line);
            }
            foreach (var node in parts.Children)
            {
                if (!HasNames(node))
                {
                    throw new CodeException($"{node.Name} needs its properties below it.", node.Line);
                }
                string name = ownerType.Part;
                if (node.Child(TypeWord) is { } type)
                {
                    name = type.Text ?? "";
                    if (name != ownerType.Part && !(ownerType.HasSeparators && name == ControlTypes.Separator))
                    {
                        throw new CodeException($"{ownerType.Parts} can only have the type {ownerType.Part}{(ownerType.HasSeparators ? " or " + ControlTypes.Separator : "")}.", type.Line);
                    }
                }
                var item = new FormItem { Name = node.Name, Type = name, IsPart = true, Line = node.Line };
                ReadItem(node, item);
                owner.Children.Add(item);
            }
        }

        /// <summary>The form, a control or a part, with its properties.</summary>
        private static void ReadItem(YamlNode node, FormItem item)
        {
            var type = item.ControlType;
            bool isForm = type == ControlTypes.Form;
            var names = new HashSet<string>();
            foreach (var child in node.Children)
            {
                if (!names.Add(child.Name))
                {
                    throw new CodeException($"{child.Name} is there twice.", child.Line);
                }
                if (child.Name == TypeWord)
                {
                    item.Base = isForm ? child.Text ?? "" : item.Base;
                    if (isForm && (!CodeFile.IsName(item.Base) || node.Child(IncludeWord) == null))
                    {
                        throw new CodeException($"{TypeWord} of a form is a class that inherits from Form, and needs its header: \"{IncludeWord}: BaseForm.h\".", child.Line);
                    }
                }
                else if (child.Name == IncludeWord && !item.IsPart)
                {
                    item.Include = child.Text?.Replace('\\', '/') ?? throw new CodeException($"{IncludeWord} needs the name of a header.", child.Line);
                }
                else if (child.Name == ControlsWord)
                {
                    if (!type.IsContainer)
                    {
                        throw new CodeException($"No controls can be in a {item.Type}, only in a form and in a Panel.", child.Line);
                    }
                    ReadControls(child, item);
                }
                else if (type.Parts != null && child.Name == type.Parts)
                {
                    ReadParts(child, item);
                }
                else
                {
                    ReadProperty(child, item, isForm ? "A form" : item.Type);
                }
            }
        }

        private static void ReadProperty(YamlNode node, FormItem item, string owner)
        {
            var property = ControlTypes.FindProperty(item.ControlType, node.Name);
            if (property == null && !ControlTypes.HasEvent(item.ControlType, node.Name))
            {
                throw new CodeException($"{owner} has no property and no event \"{node.Name}\".", node.Line);
            }
            string value = node.Text ?? "";
            if (node.Kind != YamlKind.Value)
            {
                if (node.Children.Exists(part => node.Kind != YamlKind.List || part.Kind != YamlKind.Value))
                {
                    throw new CodeException($"{node.Name} needs a value, or a list like [One, Two].", node.Line);
                }
                value = string.Join(property?.Kind == PropertyKind.Lines ? "\n" : ", ", node.Children.Select(part => part.Text ?? ""));
            }
            if (value.Length > 0)
            {
                item.Properties.Add(new FormProperty(node.Name, value, node.Line));
            }
        }
    }
}
