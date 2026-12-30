////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_FORMDESCRIPTION_H_
#define _FORMS_FORMDESCRIPTION_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    FormDescription: what is on a form as text, for somebody who does not look at pixels: Desktop::Describe() of another application, like McpServ. The
        library answers for every form. An application does not have to do anything for it.

    One line for each control that can be seen, below its parent and with a tab more than that:

            Form 0,0 400x300 active "Options"
            	CheckBox 12,40 200x20 checked "Show hidden files"
            	ListView 12,70 370x180 focused
            		text 16,74 24x16 "Name"
            		text 16,94 72x16 "Notes.txt"
            	Button 300,260 80x26 disabled "OK"

    The numbers are the position in the form and the size, in pixels. "text" is what the control draws, if it is not just its text. So this also works for a
        control that is only in one application. In a text, \n is a line end, \t a tab, and \" and \\ are these characters.

    A control of your own overrides TypeName(), and OnDescribe() if it has a state that others want to know:

            virtual const char *TypeName(void) { return "ClockFace"; }
            virtual void OnDescribe(FormDescription *pOut) { Control::OnDescribe(pOut); pOut->AddState("alarm at %u:%02u", this->uHour, this->uMinute); }
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Painter.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class Control;
class Form;

class FormDescription {
public:
	//For OnDescribe():
	void SetText(const char *sText) { this->sControlText = sText; }	//NULL for none. It must stay until OnDescribe() has returned.
	void AddState(const char *sFormat, ...) __attribute__((format(printf, 2, 3)));	//A word or a few, like "checked".

	void AddPart(const Rect &rArea, const char *sText);				//Something to click in the control that has no text, like a picture. In the control.

	//For the library:
	FormDescription(void);
	~FormDescription(void);
	static void Answer(Form *pForm, uint uId);		//See FORMEVENT_DESCRIBE.
	void OnText(const Rect &rText, const Rect &rClip, const char *sText, uint uLength);	//The Painter draws this, in the form.

private:
	typedef struct _tag_Drawn_Text { Rect rArea; uint uStart; uint uLength; } DRAWNTEXT;	//In pText.

	FormDescription(const FormDescription &);
	FormDescription &operator=(const FormDescription &);

	void AddControl(Control *pControl, Painter *pPainter, const Rect &rClip, uint uLevel);
	void AddLine(uint uLevel, const char *sWhat, const Rect &rArea);
	void Add(const char *pText, uint uLength);
	void AddDrawn(const Rect &rArea, const char *sText, uint uLength, bool bMerge);
	void AddQuoted(const char *pText, uint uLength);
	bool IsShadow(uint uDrawn) const;

	char *pOut;
	uint uOut;
	const char *sControlText;
	Rect rControl;				//In the form. Of the control that is described now.
	Rect rSeen;
	char sState[256];
	DRAWNTEXT *pTexts;			//Of the control that is painted now.
	uint uTexts;
	char *pText;
	uint uText;

private:
	void *pReserved[4];	//Room for new members, see Documentation\Kernel\Compatibility.md.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
