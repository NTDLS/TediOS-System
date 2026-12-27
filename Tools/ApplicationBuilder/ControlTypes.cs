namespace ApplicationBuilder
{
    /// <summary>What a value is in the file, and in the code. See ControlTypes.h.</summary>
    internal enum PropertyKind
    {
        Text,
        Lines,
        Number,
        Pair,
        Bool,
        Color,
        Option,
        Flags,
        Character,
        Image,
        Icon,
        Shortcut,
        Control,
        Constructor,
        Start
    }

    /// <param name="Options">The name and constant of each one. For a control it is the type that it needs.</param>
    /// <param name="Default">What the control has by itself.</param>
    internal sealed record PropertyType(string Name, PropertyKind Kind, string Options = "", string? Default = null);

    /// <param name="Events">Its own.</param>
    /// <param name="IsContainer">Other controls can be in it.</param>
    /// <param name="IsVisible">It has a place on the form, and what all controls have.</param>
    /// <param name="Without">What it does not have of that.</param>
    /// <param name="Parts">What its parts are called in the file.</param>
    /// <param name="Part">The type of each one.</param>
    /// <param name="MaxParts">0 if any number can be there.</param>
    internal sealed record ControlType(string Name, PropertyType[] OwnProperties, string Events, bool IsContainer = false, bool IsVisible = true,
        string Without = "", string? Parts = null, string Part = "", bool HasSeparators = false, int MaxParts = 0);

    /// <summary>
    /// The controls that a .form file can have. The same tables as in Source\Common\FormFiles\ControlTypes.cpp: a change of one belongs in the other too.
    /// </summary>
    internal static class ControlTypes
    {
        public const string Separator = "Separator";

        private const string CommonEvents = "Click DoubleClick TextChanged Resize GotFocus LostFocus ItemDrag DragOver DragLeave DragDrop";

        /// <summary>What all controls have, after their own.</summary>
        private static readonly PropertyType[] s_common =
        [
            new("Text", PropertyKind.Text),
            new("Location", PropertyKind.Pair),
            new("Size", PropertyKind.Pair),
            new("Anchor", PropertyKind.Flags, "Left ANCHOR_LEFT Top ANCHOR_TOP Right ANCHOR_RIGHT Bottom ANCHOR_BOTTOM", "Left, Top"),
            new("BackColor", PropertyKind.Color),
            new("ForeColor", PropertyKind.Color),
            new("Enabled", PropertyKind.Bool, Default: "true"),
            new("Visible", PropertyKind.Bool, Default: "true"),
            new("TabStop", PropertyKind.Bool),
            new("AllowDrop", PropertyKind.Bool, Default: "false"),
            new("AllowDropFiles", PropertyKind.Bool, Default: "false"),
            new("ContextMenu", PropertyKind.Control, "ContextMenu")
        ];

        private static readonly PropertyType[] s_form =
        [
            new("BorderStyle", PropertyKind.Option, "None FORMBORDER_NONE Fixed FORMBORDER_FIXED Sizable FORMBORDER_SIZABLE", "Sizable"),
            new("Text", PropertyKind.Text),
            new("ClientSize", PropertyKind.Pair),
            new("MinimumSize", PropertyKind.Pair),
            new("Icon", PropertyKind.Icon),
            new("Image", PropertyKind.Image),
            new("ShowIcon", PropertyKind.Bool, Default: "true"),
            new("CanMinimize", PropertyKind.Bool, Default: "true"),
            new("CanMaximize", PropertyKind.Bool, Default: "true"),
            new("CanClose", PropertyKind.Bool, Default: "true"),
            new("CanActivate", PropertyKind.Bool, Default: "true"),
            new("ShowInTaskbar", PropertyKind.Bool, Default: "true"),
            new("Layer", PropertyKind.Option, "Normal 0 Bottom FORM_BOTTOM Topmost FORM_TOPMOST", "Normal"),
            new("BackColor", PropertyKind.Color, Default: "COLOR_FACE"),
            new("ForeColor", PropertyKind.Color, Default: "COLOR_TEXT"),
            new("AllowDrop", PropertyKind.Bool, Default: "false"),
            new("AllowDropFiles", PropertyKind.Bool, Default: "false"),
            new("AcceptButton", PropertyKind.Control, "Button"),
            new("CancelButton", PropertyKind.Control, "Button"),
            new("ContextMenu", PropertyKind.Control, "ContextMenu")
        ];

        private static readonly PropertyType[] s_none = [];

        private static readonly PropertyType[] s_button =
        [
            new("Icon", PropertyKind.Icon),
            new("Image", PropertyKind.Image),
            new("DialogResult", PropertyKind.Option, "None DIALOG_NONE Ok DIALOG_OK Cancel DIALOG_CANCEL Yes DIALOG_YES No DIALOG_NO", "None")
        ];

        private static readonly PropertyType[] s_checkBox =
        [
            new("AutoSize", PropertyKind.Bool, Default: "true"),
            new("Checked", PropertyKind.Bool, Default: "false")
        ];

        private static readonly PropertyType[] s_colorPicker = [new("Color", PropertyKind.Color, Default: "0x000000")];

        private static readonly PropertyType[] s_comboBox =
        [
            new("Items", PropertyKind.Lines),
            new("SelectedIndex", PropertyKind.Number, Default: "-1")
        ];

        private static readonly PropertyType[] s_imageBox =
        [
            new("Image", PropertyKind.Image),
            new("Panning", PropertyKind.Bool, Default: "false")
        ];

        private static readonly PropertyType[] s_label =
        [
            new("AutoSize", PropertyKind.Bool, Default: "true"),
            new("TextAlign", PropertyKind.Option, "Left TEXTALIGN_LEFT Center TEXTALIGN_CENTER Right TEXTALIGN_RIGHT", "Left")
        ];

        private static readonly PropertyType[] s_lineChart = [new("ValueText", PropertyKind.Text)];

        private static readonly PropertyType[] s_listBox =
        [
            new("Border", PropertyKind.Bool, Default: "true"),
            new("AlignUnits", PropertyKind.Bool, Default: "false"),
            new("MultiSelect", PropertyKind.Bool, Default: "false"),
            new("Items", PropertyKind.Lines),
            new("SelectedIndex", PropertyKind.Number, Default: "-1")
        ];

        private static readonly PropertyType[] s_listView =
        [
            new("CheckBoxes", PropertyKind.Bool, Default: "false"),
            new("MultiSelect", PropertyKind.Bool, Default: "false")
        ];

        private static readonly PropertyType[] s_panel =
        [
            new("BorderStyle", PropertyKind.Option, "None PANELBORDER_NONE Line PANELBORDER_LINE Group PANELBORDER_GROUP", "None")
        ];

        private static readonly PropertyType[] s_picture =
        [
            new("SizeMode", PropertyKind.Option, "Normal PICTURE_NORMAL Center PICTURE_CENTER Stretch PICTURE_STRETCH Zoom PICTURE_ZOOM AutoSize PICTURE_AUTOSIZE", "Normal"),
            new("Border", PropertyKind.Bool, Default: "false"),
            new("Image", PropertyKind.Image)
        ];

        private static readonly PropertyType[] s_progressBar =
        [
            new("Range", PropertyKind.Pair, Default: "0, 100"),
            new("Value", PropertyKind.Number, Default: "0"),
            new("ShowText", PropertyKind.Bool, Default: "false")
        ];

        private static readonly PropertyType[] s_radioButton =
        [
            new("AutoSize", PropertyKind.Bool, Default: "true"),
            new("Checked", PropertyKind.Bool, Default: "false")
        ];

        private static readonly PropertyType[] s_scrollBar =
        [
            new("Vertical", PropertyKind.Constructor, Default: "true"),
            new("Range", PropertyKind.Pair, Default: "0, 0"),
            new("SmallChange", PropertyKind.Number, Default: "1"),
            new("Value", PropertyKind.Number, Default: "0")
        ];

        private static readonly PropertyType[] s_slider =
        [
            new("Range", PropertyKind.Pair, Default: "0, 100"),
            new("Steps", PropertyKind.Pair, Default: "1, 10"),
            new("Value", PropertyKind.Number, Default: "0")
        ];

        private static readonly PropertyType[] s_splitter =
        [
            new("Vertical", PropertyKind.Constructor, Default: "true"),
            new("Limits", PropertyKind.Pair)
        ];

        private static readonly PropertyType[] s_tabStrip =
        [
            new("CloseButtons", PropertyKind.Bool, Default: "false"),
            new("Items", PropertyKind.Lines),
            new("SelectedIndex", PropertyKind.Number, Default: "0")
        ];

        private static readonly PropertyType[] s_textBox =
        [
            new("MaxLength", PropertyKind.Number, Default: "255"),
            new("PasswordChar", PropertyKind.Character),
            new("ReadOnly", PropertyKind.Bool, Default: "false")
        ];

        private static readonly PropertyType[] s_textEditor =
        [
            new("LineNumbers", PropertyKind.Bool, Default: "false"),
            new("ReadOnly", PropertyKind.Bool, Default: "false")
        ];

        private static readonly PropertyType[] s_timer =
        [
            new("Interval", PropertyKind.Number, Default: "1000"),
            new("Enabled", PropertyKind.Start, Default: "false")
        ];

        private static readonly PropertyType[] s_treeView = [new("MultiSelect", PropertyKind.Bool, Default: "false")];

        private static readonly PropertyType[] s_menu = [new("Text", PropertyKind.Text)];

        private static readonly PropertyType[] s_menuItem =
        [
            new("Text", PropertyKind.Text),
            new("Shortcut", PropertyKind.Shortcut),
            new("Icon", PropertyKind.Icon),
            new("Image", PropertyKind.Image),
            new("Checked", PropertyKind.Bool, Default: "false"),
            new("Enabled", PropertyKind.Bool, Default: "true")
        ];

        private static readonly PropertyType[] s_toolBarButton =
        [
            new("Icon", PropertyKind.Icon),
            new("Image", PropertyKind.Image),
            new("Hint", PropertyKind.Text),
            new("Enabled", PropertyKind.Bool, Default: "true")
        ];

        private static readonly PropertyType[] s_statusBarPanel =
        [
            new("Text", PropertyKind.Text),
            new("Width", PropertyKind.Number, Default: "100")
        ];

        private static readonly PropertyType[] s_listViewColumn =
        [
            new("Text", PropertyKind.Text),
            new("Width", PropertyKind.Number, Default: "0"),
            new("Right", PropertyKind.Bool, Default: "false"),
            new("Units", PropertyKind.Bool, Default: "false")
        ];

        private static readonly PropertyType[] s_treeListColumn =
        [
            new("Text", PropertyKind.Text),
            new("Width", PropertyKind.Number, Default: "0"),
            new("Editable", PropertyKind.Bool, Default: "false")
        ];

        public static readonly ControlType Form = new("Form", s_form, "Closed Activated Deactivated", IsContainer: true);

        /// <summary>A control of the application: only what all controls have.</summary>
        public static readonly ControlType Custom = new("", s_none, "");

        private static readonly ControlType[] s_partTypes =
        [
            new("Menu", s_menu, "Opening", IsVisible: false, Parts: "Items", Part: "MenuItem", HasSeparators: true),
            new("MenuItem", s_menuItem, "Click", IsVisible: false, Parts: "Items", Part: "MenuItem", HasSeparators: true),
            new("ToolBarButton", s_toolBarButton, "Click", IsVisible: false),
            new("StatusBarPanel", s_statusBarPanel, "", IsVisible: false),
            new("ListViewColumn", s_listViewColumn, "", IsVisible: false),
            new("TreeListColumn", s_treeListColumn, "", IsVisible: false),
            new(Separator, s_none, "", IsVisible: false)
        ];

        private static readonly ControlType[] s_types =
        [
            new("Button", s_button, ""),
            new("CheckBox", s_checkBox, "CheckedChanged"),
            new("ColorPicker", s_colorPicker, "ColorChanged"),
            new("ComboBox", s_comboBox, "SelectedIndexChanged"),
            new("ConsoleView", s_none, "Ended"),
            new("ContextMenu", s_none, "Opening", IsVisible: false, Parts: "Items", Part: "MenuItem", HasSeparators: true),
            new("DataGrid", s_none, "SelectedCellChanged CellActivated SortClicked"),
            new("ImageBox", s_imageBox, "ZoomChanged"),
            new("Label", s_label, ""),
            new("LineChart", s_lineChart, ""),
            new("ListBox", s_listBox, "SelectedIndexChanged ItemActivated"),
            new("ListView", s_listView, "SelectedRowChanged RowActivated RowCheckChanged SortClicked ColumnResized", Parts: "Columns", Part: "ListViewColumn", MaxParts: 10),
            new("MainMenu", s_none, "", Without: "Text Location Size Anchor TabStop", Parts: "Items", Part: "Menu", MaxParts: 12),
            new("Panel", s_panel, "", IsContainer: true),
            new("Picture", s_picture, ""),
            new("ProgressBar", s_progressBar, ""),
            new("RadioButton", s_radioButton, "CheckedChanged"),
            new("ScrollBar", s_scrollBar, "Scroll"),
            new("Slider", s_slider, "Changed Chosen"),
            new("Splitter", s_splitter, "Moved"),
            new("StatusBar", s_none, "", Without: "Location Size Anchor TabStop", Parts: "Panels", Part: "StatusBarPanel", MaxParts: 6),
            new("TabStrip", s_tabStrip, "SelectedIndexChanged CloseClicked"),
            new("TextBox", s_textBox, ""),
            new("TextEditor", s_textEditor, "CursorMoved Changed"),
            new("Timer", s_timer, "Tick", IsVisible: false),
            new("ToolBar", s_none, "HintChanged", Without: "Text TabStop", Parts: "Buttons", Part: "ToolBarButton", HasSeparators: true),
            new("TreeList", s_none, "SelectedRowChanged RowActivated RowToggled CellEdited ButtonClicked", Parts: "Columns", Part: "TreeListColumn", MaxParts: 6),
            new("TreeView", s_treeView, "AfterSelect BeforeExpand NodeActivated")
        ];

        /// <summary>What code on a form uses from Form and Control. With such a name, a member would hide it.</summary>
        private static readonly HashSet<string> s_reserved = [.. ("Activate Activated Add AllowDrop AllowDropFiles Anchor BackColor BorderStyle Bounds CanDock CanFocus CenterToScreen Click ClickMenu "
            + "ClientHeight ClientRect ClientWidth Close Closed Contains ContentRect Control Deactivated DialogResult DoDragDrop DoDragFiles Dock "
            + "DoubleClick DragButton DragDrop DragEffect DragFileCount DragFiles DragLeave DragModifiers DragOver DragSource DragX DragY Enabled "
            + "FindForm Focus Focused ForeColor Form FormState FormX FormY GetContextMenu GotFocus Height Invalidate IsActive Icon IsBusy "
            + "IsDrawnActive IsMouseOver IsOpen IsPressed IsShown ItemDrag Left LostFocus Maximize MenuItem Minimize MouseThrough OnClick OnClosed "
            + "OnClosing OnConsoleChanged OnDescribe OnDesktopChanged OnDoubleClick OnDragLeave OnDragOver OnFontChanged OnGotFocus OnKeyDown "
            + "OnLostFocus OnMnemonic OnMouseDown OnMouseEnter OnMouseLeave OnMouseMove OnMouseUp OnMouseWheel OnPaint OnResize OnScreenSize "
            + "OnSystemKey OnTextChanged Parent PerformClick Remove Resize Restore SetAcceptButton SetAllowDrop SetAllowDropFiles SetAnchor "
            + "SetBackColor SetBorderStyle SetBounds SetCanActivate SetCanClose SetCanMaximize SetCanMinimize SetCancelButton SetClientSize "
            + "SetContextMenu SetDialogResult SetDragEffect SetDragText SetEnabled SetForeColor SetIcon SetLayer SetLocation SetMainMenu "
            + "SetMinimumSize SetMouseOwner SetMouseThrough SetShowIcon SetShowInTaskbar SetSize SetStatusBar SetTabStop SetTag SetText SetVisible "
            + "Show ShowDialog ShowsFocus TabStop Tag TakesKey Text TextChanged ToolBarButton Top TypeName Visible Width").Split(' ')];

        /// <summary>The last ones are other names of keys that are there already.</summary>
        private static readonly (string Name, string Code)[] s_keys =
        [
            ("Left", "KEY_ARROWLEFT"),
            ("Right", "KEY_ARROWRIGHT"),
            ("Up", "KEY_ARROWUP"),
            ("Down", "KEY_ARROWDOWN"),
            ("Home", "KEY_HOME"),
            ("End", "KEY_END"),
            ("PgUp", "KEY_PAGEUP"),
            ("PgDn", "KEY_PAGEDOWN"),
            ("Del", "KEY_DELETE"),
            ("Ins", "KEY_INSERT"),
            ("Space", "KEY_SPACE"),
            ("Enter", "KEY_RETURN"),
            ("Backspace", "KEY_BACKSPACE"),
            ("Tab", "KEY_TAB"),
            ("Break", "KEY_BREAK"),
            ("[", "KEY_BRACKET_LEFT"),
            ("]", "KEY_BRACKET_RIGHT"),
            ("-", "KEY_MINUS"),
            ("PageUp", "KEY_PAGEUP"),
            ("PageDown", "KEY_PAGEDOWN"),
            ("Delete", "KEY_DELETE"),
            ("Insert", "KEY_INSERT"),
            ("Return", "KEY_RETURN")
        ];

        /// <summary>Null if there is none.</summary>
        public static ControlType? Find(string name)
        {
            return Array.Find(s_types, type => type.Name == name);
        }

        /// <summary>The same for a part, like MenuItem or Separator.</summary>
        public static ControlType? FindPart(string name)
        {
            return Array.Find(s_partTypes, type => type.Name == name);
        }

        /// <summary>Also what all controls have, in the order in which the code sets them.</summary>
        public static IEnumerable<PropertyType> Properties(ControlType type)
        {
            //The place of a form is on the desktop, so its list has all that it needs.
            string[] without = type.Without.Split(' ');
            return type.IsVisible && type != Form ? type.OwnProperties.Concat(s_common.Where(property => !without.Contains(property.Name))) : type.OwnProperties;
        }

        public static PropertyType? FindProperty(ControlType type, string name)
        {
            return Properties(type).FirstOrDefault(property => property.Name == name);
        }

        public static bool HasEvent(ControlType type, string name)
        {
            return type.Events.Split(' ').Contains(name) || (type.IsVisible && CommonEvents.Split(' ').Contains(name));
        }

        public static IEnumerable<string> OptionNames(PropertyType property)
        {
            return property.Options.Split(' ').Where((_, index) => index % 2 == 0);
        }

        /// <summary>Null if it is none of them.</summary>
        public static string? OptionConstant(PropertyType property, string name)
        {
            string[] words = property.Options.Split(' ');
            int index = Enumerable.Range(0, words.Length / 2).FirstOrDefault(pair => words[2 * pair] == name, -1);
            return index >= 0 ? words[2 * index + 1] : null;
        }

        /// <summary>A form has a member with that name already.</summary>
        public static bool IsReserved(string name)
        {
            return s_reserved.Contains(name);
        }

        /// <summary>"ctrl+s" is "KEY_S, KEYMOD_CTRL" in the code. Null if it is no shortcut.</summary>
        public static string? ReadShortcut(string text)
        {
            string[] names = ["Ctrl", "Alt", "Shift"];
            string[] parts = text.Replace(" ", "").Split('+');
            var modifiers = new HashSet<string>(parts[..^1], StringComparer.OrdinalIgnoreCase);
            string? code = KeyCode(parts[^1]);
            if (code == null || modifiers.Except(names, StringComparer.OrdinalIgnoreCase).Any())
            {
                return null;
            }
            string all = string.Join(" | ", names.Where(modifiers.Contains).Select(name => "KEYMOD_" + name.ToUpperInvariant()));
            return $"{code}, {(all.Length > 0 ? all : "0")}";
        }

        private static string? KeyCode(string key)
        {
            string upper = key.ToUpperInvariant();
            if (upper.Length == 1 && char.IsAsciiLetterOrDigit(upper[0]))
            {
                return "KEY_" + upper;
            }
            if (Enumerable.Range(1, 12).Any(number => upper == $"F{number}"))
            {
                return "KEY_" + upper;
            }
            return Array.Find(s_keys, item => item.Name.Equals(key, StringComparison.OrdinalIgnoreCase)).Code;
        }
    }
}
