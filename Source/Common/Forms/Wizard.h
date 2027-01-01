////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_WIZARD_H_
#define _FORMS_WIZARD_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Wizard: pages that are gone through one after the other, like in a setup. It draws a bar at the top with a picture, the title and
        the description of the page, a line under it, and a line above its own buttons: Back, Next and Cancel. A page is any
        control, normally a Panel with the controls of that step. Only the current one is visible.

            this->Steps.SetBounds(0, 0, this->ClientWidth(), this->ClientHeight());
            this->Steps.AddPage(&this->NamePage, "Your name", "Who is this for?", "&Next");
            this->Steps.AddPage(&this->DonePage, "Done", "Everything is set.", "&Finish");
            this->Steps.NextClicked.Add(this, &MyForm::OnNext);
            this->Add(&this->Steps);
            this->SetAcceptButton(this->Steps.NextButton());
            this->SetCancelButton(this->Steps.CancelButton());

    Another page starts with the focus on Next. For the first one, call NextButton()->Focus() after adding the wizard to the form.

    Back goes to the page before by itself. Next only raises NextClicked: the form decides, and calls ShowNext() to go on.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Control.h"
#include "Button.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define WIZARD_MAX_PAGES		16
#define WIZARD_HEADER_HEIGHT	64	//The bar at the top, without its line.
#define WIZARD_FOOTER_HEIGHT	48	//The line at the bottom and the buttons.

class Wizard : public Control {
public:
	virtual const char *TypeName(void) { return "Wizard"; }
	Wizard(void);
	virtual ~Wizard(void);

	//The page is moved into the wizard and fills the room between the lines. sNext is the text of the Next button on it. The first
	//	page that is added is displayed. False with WIZARD_MAX_PAGES pages already, or without memory.
	bool AddPage(Control *pPage, const char *sTitle, const char *sDescription, const char *sNext = "&Next");

	void ShowPage(uint uPage);
	void ShowNext(void);							//The page after this one, if there is one.
	uint CurrentPage(void) { return this->uPage; }	//From 0.
	uint PageCount(void) { return this->uPages; }

	void SetImage(const Image *pImage);				//At the left of the bar. Not owned: it has to stay. NULL for none.
	void SetCanGoBack(bool bCan);					//True: Back is displayed after the first page.
	void SetCanCancel(bool bCan);					//True: Cancel is displayed.

	Button *NextButton(void) { return &this->Next; }		//For Form::SetAcceptButton().
	Button *CancelButton(void) { return &this->Cancel; }	//For Form::SetCancelButton().

	EventHandler NextClicked;
	EventHandler CancelClicked;
	EventHandler PageChanged;

protected:
	virtual void OnPaint(Painter *pPainter);
	virtual void OnResize(void);

private:
	typedef struct _tag_Wizard_Page {
		Control *pControl;
		char *sTitle;
		char *sDescription;
		char *sNext;
	} PAGE;

	void Arrange(void);						//Puts the pages and buttons where they belong, and displays those of the page.
	void OnBack(Component *pSender);
	void OnNext(Component *pSender);
	void OnCancel(Component *pSender);

	Button Back;
	Button Next;
	Button Cancel;
	PAGE Pages[WIZARD_MAX_PAGES];
	uint uPages;
	uint uPage;
	const Image *pImage;
	bool bCanGoBack;
	bool bCanCancel;

protected:
	//Room for new virtual functions, see Documentation\Kernel\Compatibility.md.
	virtual void ReservedWizard1(void);
	virtual void ReservedWizard2(void);

private:
	void *pReserved[4];	//Room for new members, see Documentation\Kernel\Compatibility.md.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
