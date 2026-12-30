# LinkLabel

A hyperlink: underlined text in the color of a link. A click, or Enter or Space when it has the focus, follows it.

`#include "Common/Forms/LinkLabel.h"` (or `Forms.h`). Derives from [Label](Label.md), which has `SetAutoSize()` and `SetTextAlign()`.

```yaml
Website:
  Type: LinkLabel
  Text: The website
  Address: https://example.com
  Location: [16, 66]
```

## Members

| Member | |
|---|---|
| `LinkLabel(void)` | A tab stop, without text |
| `void SetAddress(const char *sAddress)` | What it leads to. `NULL` or `""`: the text is the address |
| `const char *Address(void)` | The address, or without one the text |
| `virtual const char *TypeName(void)` | `"LinkLabel"` |

## What following does

The event `Click` of [Control](Control.md) is raised. Then an address that starts with `http://`, `https://` or `www.` opens in the Browser. When there is no
Browser, a message says so. For anything else only `Click` happens, so an application can follow its own links there.

The text is one line. The pointer of the mouse does not change over it.
