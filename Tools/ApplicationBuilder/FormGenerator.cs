using System.Text;
using System.Text.RegularExpressions;

namespace ApplicationBuilder
{
    /// <summary>
    /// Makes MainFormDesign.h and MainFormDesign.cpp from MainForm.form, next to it: the class from which the MainForm of the application inherits. The same as
    /// the FormGenerator in Source\Common\FormFiles\FormFile.cpp: a change of one belongs in the other too.
    /// </summary>
    internal sealed partial class FormGenerator
    {
        private const string Design = "Design";
        private const string ToolBar = "ToolBar";

        private readonly string _path;
        private readonly string _class;
        private readonly string? _resourcesPath;
        private readonly bool _isLibrary;
        private readonly FormItem _form;
        private ResourceFile? _images;                          //Set when one of them is used.
        private readonly List<string> _icons = [];              //The files that are used.
        private readonly HashSet<string> _names = [];           //Of the controls and their parts.
        private readonly HashSet<string> _bars = [];            //The types of which a form can only have one, that it has.
        private readonly List<string> _includes = [];
        private readonly List<string> _handlers = [];
        private string _lastBar = "";                           //The ToolBar on the form that the next one is below.
        private readonly StringBuilder _members = new();
        private readonly List<string> _constructed = [];
        private readonly StringBuilder _body = new();
        private readonly StringBuilder _ending = new();         //The events, after all values: a value can raise one, and the class of the application is not there yet.

        /// <param name="path">The .form.</param>
        /// <param name="resourcesPath">Resources.yaml, null without one.</param>
        /// <param name="isLibrary">A library of TediOS: its headers are also in the SDK, so they find the others as "../Forms/Forms.h".</param>
        public FormGenerator(string path, string? resourcesPath, bool isLibrary)
        {
            _path = path;
            _class = Path.GetFileNameWithoutExtension(path);
            _resourcesPath = resourcesPath;
            _isLibrary = isLibrary;
            _form = FormFile.Read(path);
        }

        public void Generate()
        {
            if (!CodeFile.IsName(_class) || ControlTypes.Find(_class) != null || ControlTypes.IsReserved(_class))
            {
                throw new CodeException($"The file can not be named {_class}{FormFile.Extension}: that is the name of the class too, like MainForm.", 0);
            }
            foreach (var item in _form.Descendants())
            {
                CheckName(item);
            }
            AddItem(_form, "this->", "");
            string start = Path.Combine(Path.GetDirectoryName(_path)!, _class + Design);
            CodeFile.Write(start + ".h", GetHeader());
            CodeFile.Write(start + ".cpp", GetSource());
        }

        private void CheckName(FormItem item)
        {
            string name = item.Name;
            if (!CodeFile.IsName(name))
            {
                throw new CodeException($"\"{name}\" can not be a name in C++: use letters, digits and _, start with a letter, and no word of the language.", item.Line);
            }
            if (ControlTypes.IsReserved(name) || ControlTypes.Find(name) != null || name == item.Type || name == _class)
            {
                throw new CodeException($"{name} is something else in a form already. Use another name, like My{name}.", item.Line);
            }
            if (!_names.Add(name))
            {
                throw new CodeException(item.IsPart ? $"There is another {name} on this form." : $"There are two controls {name}.", item.Line);
            }
        }

        private static void AddOnce(List<string> list, string text)
        {
            if (!list.Contains(text))
            {
                list.Add(text);
            }
        }

        private static string[] PartsOf(string value)
        {
            return value.Split(", ");
        }

        private static bool IsNumber(string text)
        {
            return Number().IsMatch(text); //C++ reads 010 as 8.
        }

        /// <summary>Null if the value is right, otherwise why not.</summary>
        private static string? FindMistake(PropertyType type, string value)
        {
            string name = type.Name + " ";
            string[] parts = PartsOf(value);
            switch (type.Kind)
            {
                case PropertyKind.Number:
                    return IsNumber(value) ? null : name + "needs a whole number.";
                case PropertyKind.Pair:
                    return parts.Length == 2 && parts.All(IsNumber) ? null : name + "needs two whole numbers, like [20, 60].";
                case PropertyKind.Bool or PropertyKind.Constructor or PropertyKind.Start:
                    return value is "true" or "false" ? null : name + "is true or false.";
                case PropertyKind.Color:
                    return Color().IsMatch(value) ? null : name + "needs a color, like 0xE0E0E0, or one of the theme, like COLOR_CONTENT.";
                case PropertyKind.Option or PropertyKind.Flags:
                    bool isFlags = type.Kind == PropertyKind.Flags;
                    return parts.All(part => ControlTypes.OptionConstant(type, part) != null) && (isFlags || parts.Length == 1) ? null
                        : $"{name}is {(isFlags ? "any" : "one")} of {string.Join(", ", ControlTypes.OptionNames(type))}.";
                case PropertyKind.Shortcut:
                    return ControlTypes.ReadShortcut(value) != null ? null : name + "needs a key, like F5 or Ctrl+S.";
                case PropertyKind.Character:
                    return value.Length == 1 ? null : name + "is one character.";
                default:
                    return null;
            }
        }

        /// <summary>As C++, after it was checked.</summary>
        private string GetArgument(PropertyType type, FormProperty property)
        {
            string value = property.Value;
            if (FindMistake(type, value) is { } mistake)
            {
                throw new CodeException(mistake, property.Line);
            }
            switch (type.Kind)
            {
                case PropertyKind.Text:
                    return CodeFile.Quote(value);
                case PropertyKind.Option or PropertyKind.Flags:
                    return string.Join(" | ", PartsOf(value).Select(part => ControlTypes.OptionConstant(type, part)));
                case PropertyKind.Character:
                    return value switch { "'" => @"'\''", @"\" => @"'\\'", _ => $"'{value}'" };
                case PropertyKind.Control:
                    return GetControl(type, property);
                case PropertyKind.Icon:
                    return GetIcon(property);
                case PropertyKind.Shortcut:
                    return ControlTypes.ReadShortcut(value)!;
                case PropertyKind.Image:
                    return GetImage(property);
                default:
                    return value;
            }
        }

        /// <summary>Another one on this form.</summary>
        private string GetControl(PropertyType type, FormProperty property)
        {
            string value = property.Value;
            var other = _form.Descendants().FirstOrDefault(item => item.Name == value)
                ?? throw new CodeException($"{property.Name} needs the name of a control of this form. There is no {value}.", property.Line);
            if (other.Type != type.Options && other.ControlType != ControlTypes.Custom) //One of the application can inherit from it.
            {
                throw new CodeException($"{property.Name} needs a {type.Options}, and {value} is a {other.Type}.", property.Line);
            }
            return "&this->" + value;
        }

        private string GetIcon(FormProperty property)
        {
            string icon = property.Value.Replace('/', '\\');
            string full = Path.GetFullPath(icon, Path.GetDirectoryName(_path)!);
            if (!Path.GetExtension(full).Equals(".png", StringComparison.OrdinalIgnoreCase) || !File.Exists(full))
            {
                throw new CodeException($"{property.Name} {(File.Exists(full) ? "needs a .png file:" : "needs a file. This one was not found:")} {full}", property.Line);
            }
            AddOnce(_icons, icon);
            return $"gIcon{_icons.IndexOf(icon)}.GetImage()";
        }

        private string GetImage(FormProperty property)
        {
            if (_resourcesPath == null)
            {
                throw new CodeException($"{property.Name} needs an image of {ResourceFile.FileName}, but the project has none.", property.Line);
            }
            _images ??= new ResourceFile(_resourcesPath);
            return _images.HasImage(property.Value) ? $"{ResourceFile.Name}::{property.Value}.GetImage()"
                : throw new CodeException($"There is no image {property.Value} in {ResourceFile.FileName}.", property.Line);
        }

        private void AddProperty(FormItem item, PropertyType type, FormProperty property, string target)
        {
            if (type.Kind == PropertyKind.Lines)
            {
                foreach (string line in property.Value.Split('\n'))
                {
                    AddLine($"{target}Add({CodeFile.Quote(line)});");
                }
                return;
            }
            string value = GetArgument(type, property);
            switch (type.Kind)
            {
                case PropertyKind.Constructor:
                    _constructed.Add($"{item.Name}({value})");
                    return;
                case PropertyKind.Start:
                    _ending.Append(value == "true" ? $"\t{target}Start();\r\n" : "");
                    return;
                case PropertyKind.Icon:
                case PropertyKind.Image when item == _form:
                    AddLine($"{target}{(item == _form ? "SetIcon" : "SetImage")}({value});");
                    if (item.Has("Icon") && item.Has("Image"))
                    {
                        throw new CodeException($"{(item == _form ? "A form" : item.Name)} can have an Icon or an Image, not both.", property.Line);
                    }
                    return;
            }
            //Both at once, at the place of the first one.
            if (type.Name is "Location" or "Size" && item.Has("Location") && item.Find("Size") is { } size)
            {
                if (type.Name == "Location")
                {
                    AddLine($"{target}SetBounds({value}, {size.Value});");
                }
                return;
            }
            AddLine($"{target}Set{type.Name}({value});");
        }

        private void AddLine(string text)
        {
            _body.Append($"\t{text}\r\n");
        }

        private void AddHandlers(FormItem item, string target)
        {
            foreach (var property in item.Properties.Where(property => ControlTypes.HasEvent(item.ControlType, property.Name)))
            {
                string name = property.Value;
                bool isName = CodeFile.IsName(name);
                if (!isName || ControlTypes.IsReserved(name) || ControlTypes.Find(name) != null || _names.Contains(name) || name == _class)
                {
                    throw new CodeException($"\"{name}\" can not be the name of the function for {property.Name}{(isName ? ": it is something else in this form already." : ".")}", property.Line);
                }
                AddOnce(_handlers, name);
                _ending.Append($"\t{target}{property.Name}.Add(this, &{_class}{Design}::{name});\r\n");
            }
        }

        /// <param name="target">How the functions of the owner are called.</param>
        private void AddPart(FormItem item, string target)
        {
            string member = "this->" + item.Name;
            string text = CodeFile.Quote(item.Value("Text"));
            if (item.Type == ControlTypes.Separator)
            {
                AddLine(target + "AddSeparator();");
                return;
            }
            //All values are checked here, also those that are not set by a function of their own.
            var properties = ControlTypes.Properties(item.ControlType).ToList();
            var values = properties.Select(type => item.Find(type.Name) is { } property ? GetArgument(type, property) : type.Default ?? "").ToList();
            int set = 1;                //The first property that is set after the part is there.
            string type = "int ";       //Its index.
            switch (item.Type)
            {
                case "Menu":
                case "MenuItem":
                    type = item.Type == "Menu" ? "ContextMenu *" : "MenuItem *";
                    AddLine($"{member} = {target}Add({text});");
                    break;
                case "ToolBarButton":
                    type = "ToolBarButton *";
                    if (item.Has("Icon") && item.Has("Image"))
                    {
                        throw new CodeException($"{item.Name} can have an Icon or an Image, not both.", item.Find("Icon")!.Line);
                    }
                    string picture = item.Has("Image") ? values[1] : item.Has("Icon") ? values[0] : "NULL";
                    AddLine($"{member} = {target}Add({picture}, {CodeFile.Quote(item.Value("Hint"))});");
                    set = 3;
                    break;
                case "StatusBarPanel":
                    AddLine($"{member} = {target}AddPanel({values[1]});");
                    if (item.Has("Text"))
                    {
                        AddLine($"{target}SetPanelText({member}, {text});");
                    }
                    set = properties.Count;
                    break;
                default:
                    AddLine($"{member} = {target}AddColumn({text}, {values[1]}{(item.Value("Right") == "true" ? ", true" : "")});");
                    if (item.Value("Units") == "true")
                    {
                        AddLine($"{target}SetColumnUnits({member});");
                    }
                    if (item.Value("Editable") == "true")
                    {
                        AddLine($"{target}SetEditable({member}, true);");
                    }
                    set = properties.Count;
                    break;
            }
            _members.Append($"\t{type}{item.Name};\r\n");
            foreach (var property in properties.Skip(set))
            {
                if (item.Find(property.Name) is { } value)
                {
                    AddProperty(item, property, value, member + "->");
                }
            }
            bool hasSubMenu = item.Type == "MenuItem" && item.Children.Count > 0;
            if (hasSubMenu)
            {
                AddLine(member + "->AddSubMenu();");
            }
            AddHandlers(item, member + "->");
            AddParts(item, member + (hasSubMenu ? "->SubMenu()->" : "->"));
        }

        private void AddParts(FormItem owner, string target)
        {
            var type = owner.ControlType;
            for (int index = 0; index < owner.Children.Count && type.Parts != null; index++)
            {
                if (type.MaxParts > 0 && index == type.MaxParts)
                {
                    throw new CodeException($"A {owner.Type} can not have more than {type.MaxParts} {type.Parts}.", owner.Children[index].Line);
                }
                AddPart(owner.Children[index], target);
            }
        }

        /// <summary>Puts it at its place. The usual ones are added with Add().</summary>
        private void AddDocked(FormItem item, string parent, bool isOnForm)
        {
            string member = "this->" + item.Name;
            if (item.Type != ToolBar)
            {
                if (!isOnForm)
                {
                    throw new CodeException($"A {item.Type} can only be on the form itself, not on a Panel.", item.Line);
                }
                AddLine($"{parent}Set{item.Type}(&{member});");
                if (!_bars.Add(item.Type))
                {
                    throw new CodeException($"A form can only have one {item.Type}.", item.Line);
                }
                return;
            }
            string top = !isOnForm ? "0" : _lastBar.Length == 0 ? parent + "ContentRect().iY" : _lastBar + ".Bounds().Bottom()";
            AddLine($"{parent}Add(&{member});");
            AddLine($"{member}.SetBounds(0, {top}, {parent}ClientWidth(), TOOLBAR_DEFAULT_HEIGHT);");
            if (!item.Has("Anchor"))
            {
                AddLine($"{member}.SetAnchor(ANCHOR_LEFT | ANCHOR_TOP | ANCHOR_RIGHT);");
            }
            _lastBar = isOnForm ? member : _lastBar;
        }

        /// <param name="target">How its functions are called, "this->" for the form.</param>
        /// <param name="parent">The same for what it is on, empty for the form.</param>
        private void AddItem(FormItem item, string target, string parent)
        {
            var type = item.ControlType;
            if (item.Include.Length > 0)
            {
                AddOnce(_includes, item.Include);
            }
            var properties = ControlTypes.Properties(type).Where(property => item.Has(property.Name)).ToList();
            foreach (var property in properties.Where(property => property.Kind != PropertyKind.Control))
            {
                AddProperty(item, property, item.Find(property.Name)!, target);
            }
            AddParts(item, target);
            if (item.IsDocked)
            {
                AddDocked(item, parent, parent == "this->");
            }
            else if (parent.Length > 0 && type.IsVisible)
            {
                AddLine($"{parent}Add(&this->{item.Name});");
            }
            //The main menu and the status bar come first: a tool bar is below the one, and the code sees what they leave.
            foreach (var child in item.Children.Where(_ => type.Parts == null).OrderBy(child => child.IsDocked && child.Type != ToolBar ? 0 : 1))
            {
                _members.Append($"\t{child.Type} {child.Name};\r\n");
                _body.Append("\r\n");
                AddItem(child, $"this->{child.Name}.", target);
            }
            var controls = properties.Where(property => property.Kind == PropertyKind.Control).ToList();
            _body.Append(controls.Count > 0 ? "\r\n" : "");
            foreach (var property in controls)
            {
                AddProperty(item, property, item.Find(property.Name)!, target);
            }
            AddHandlers(item, target);
        }

        private string GetNote()
        {
            return $"{CodeFile.Line}/*\r\n    Made from {Path.GetFileName(_path)}: do not change it here. See Documentation/Guide/Forms.md.\r\n*/\r\n{CodeFile.Line}";
        }

        private string GetHeader()
        {
            string guard = $"_{_class.ToUpperInvariant()}DESIGN_H_";
            var text = new StringBuilder($"{CodeFile.Line}#ifndef {guard}\r\n#define {guard}\r\n{GetNote()}\r\n"
                + (_isLibrary ? "" : "#include \"Common/Application/API.h\"\r\n") + $"#include \"{(_isLibrary ? ".." : "Common")}/Forms/Forms.h\"\r\n");
            _includes.ForEach(include => text.Append($"#include \"{include}\"\r\n"));
            text.Append($"\r\n{CodeFile.Line}\r\n//{_class} inherits from it{(_handlers.Count > 0 ? ", and has these functions" : "")}.\r\n");
            text.Append($"class {_class}{Design} : public {_form.Base} {{\r\nprotected:\r\n\t{_class}{Design}(void);\r\n{(_handlers.Count > 0 ? "\r\n" : "")}");
            _handlers.ForEach(handler => text.Append($"\tvirtual void {handler}(Component *pSender) = 0;\r\n"));
            return text.Append(_members.Length > 0 ? "\r\n" : "").Append(_members).Append($"}};\r\n\r\n{CodeFile.Line}#endif\r\n").ToString();
        }

        private string GetSource()
        {
            //A form of the library Forms is in Forms.h too, which has to be the first one then.
            var text = new StringBuilder($"{GetNote()}\r\n{(_isLibrary ? "#include \"../Forms/Forms.h\"\r\n" : "")}#include \"{_class}{Design}.h\"\r\n{(_icons.Count > 0 ? "#include \"Common/Imaging/Resource.h\"\r\n" : "")}");
            if (_images != null)
            {
                string header = Path.GetRelativePath(Path.GetDirectoryName(_path)!, Path.ChangeExtension(_resourcesPath!, ".h"));
                text.Append($"#include \"{header.Replace('\\', '/')}\"\r\n");
            }
            text.Append("\r\n").Append(_icons.Count > 0 ? $"{CodeFile.EmbedPragmas}\r\n{CodeFile.Line}//The icons:\r\n\r\n" : "");
            foreach (var (icon, index) in _icons.Select((icon, index) => (icon, index)))
            {
                string data = $"gData{index}";
                text.Append(CodeFile.Embedded(data, icon)).Append($"static Resource gIcon{index} = {CodeFile.ResourceValue(data)};\r\n\r\n");
            }
            string constructed = _constructed.Count > 0 ? "\r\n\t: " + string.Join(", ", _constructed) : "";
            text.Append($"{CodeFile.Line}\r\n{_class}{Design}::{_class}{Design}(void){constructed}\r\n{{\r\n").Append(_body);
            return text.Append(_ending.Length > 0 ? "\r\n" : "").Append(_ending).Append($"}}\r\n\r\n{CodeFile.Line}").ToString();
        }

        [GeneratedRegex(@"\A-?(0|[1-9][0-9]{0,8})\z")]
        private static partial Regex Number();

        [GeneratedRegex(@"\A(0x[0-9A-Fa-f]{1,6}|COLOR_[A-Z_]+)\z")]
        private static partial Regex Color();
    }
}
