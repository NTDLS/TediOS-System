////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    FrozenForms: forms, with classes that derive from several controls. It closes itself.
    Built once, for the version in Source\Common\Version.h, and then never again: it shows that applications keep running, see
        Documentation\Kernel\Compatibility.md. FrozenTest runs it. Do not add it to a build. To freeze it again after a new Major version:
        Source\Common\BuildApplication.bat Source\TestApps\Frozen\FrozenForms\FrozenForms.vdproj
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/Forms/Forms.h"
#include "Common/String.H"
#include "Common/STDLib.H"
#include "Common/sprintf.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static int iFailed = 0;

static void Check(bool bOk, const char *sWhat)
{
	if(!bOk)
	{
		printf("  FAILED: %s\n", sWhat);
		iFailed++;
	}
}

//Each one counts that the library has called what it overrides: a table of virtual functions that no longer fits would call something else.
static uint guPainted = 0;
static uint guTextChanged = 0;
static uint guResized = 0;

class MarkButton : public Button {
public:
	uint uClicks;
	MarkButton(void) : uClicks(0) { }

protected:
	virtual void OnClick(void) { this->uClicks++; Button::OnClick(); }
	virtual void OnPaint(Painter *pPainter) { guPainted |= 1; Button::OnPaint(pPainter); }
};

class MarkControl : public Control {
public:
	uint uValue;
	MarkControl(void) : uValue(1234) { }

protected:
	virtual void OnPaint(Painter *pPainter) { guPainted |= 2; Control::OnPaint(pPainter); }
	virtual void OnResize(void) { guResized++; Control::OnResize(); }
};

class MarkTextBox : public TextBox {
public:
	uint uValue;
	MarkTextBox(void) : uValue(5678) { }

protected:
	virtual void OnTextChanged(void) { guTextChanged++; TextBox::OnTextChanged(); }
	virtual void OnPaint(Painter *pPainter) { guPainted |= 4; TextBox::OnPaint(pPainter); }
};

class MarkList : public ListBox {
public:
	uint uValue;
	MarkList(void) : uValue(91011) { }

protected:
	virtual void OnPaint(Painter *pPainter) { guPainted |= 8; ListBox::OnPaint(pPainter); }
};

class MarkPanel : public Panel {
public:
	uint uValue;
	MarkPanel(void) : uValue(1213) { }

protected:
	virtual void OnPaint(Painter *pPainter) { guPainted |= 16; Panel::OnPaint(pPainter); }
};

class MainForm : public Form {
public:
	MarkPanel Frame;
	MarkButton Press;
	MarkControl Drawing;
	MarkTextBox Input;
	MarkList Items;
	Label Caption;
	CheckBox Box;
	Timer Clock;
	uint uTicks;
	uint uValue;

	MainForm(void) : uTicks(0), uValue(1415)
	{
		this->SetText("Frozen forms");
		this->SetClientSize(320, 240);
		this->Frame.SetBounds(8, 8, 300, 220);
		this->Add(&this->Frame);
		this->Caption.SetText("Frozen");
		this->Caption.SetBounds(8, 8, 120, 20);
		this->Frame.Add(&this->Caption);
		this->Press.SetText("Press");
		this->Press.SetBounds(8, 32, 80, 26);
		this->Frame.Add(&this->Press);
		this->Drawing.SetBounds(100, 32, 40, 40);
		this->Frame.Add(&this->Drawing);
		this->Input.SetBounds(8, 80, 200, 24);
		this->Frame.Add(&this->Input);
		this->Items.SetBounds(8, 112, 200, 80);
		this->Frame.Add(&this->Items);
		this->Items.Add("one");
		this->Items.Add("two");
		this->Box.SetText("Box");
		this->Box.SetBounds(220, 80, 70, 24);
		this->Frame.Add(&this->Box);
		this->Clock.Tick.Add(this, &MainForm::OnTick);
		this->Clock.SetInterval(200);
		this->Clock.Start();
	}

protected:
	virtual void OnPaint(Painter *pPainter) { guPainted |= 32; Form::OnPaint(pPainter); }

private:
	void OnTick(Component *pSender)
	{
		if(++this->uTicks == 1)
		{
			this->Input.SetText("typed");
			this->Items.SetSelectedIndex(1);
			this->Box.SetChecked(true);
			this->Drawing.SetSize(60, 40);
			this->Press.PerformClick();
			return;
		}
		this->Close();
	}
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
extern "C" int ApplicationMain(void)
{
	MainForm *pMain = new MainForm();
	Application::Run(pMain);
	Check(guPainted == 63, "each control was painted by its own function");
	Check(guTextChanged >= 1, "OnTextChanged of the text box");
	Check(guResized >= 1, "OnResize of the control");
	Check(pMain->Press.uClicks == 1, "OnClick of the button");
	Check(strcmp(pMain->Input.Text(), "typed") == 0, "text of the text box");
	Check(pMain->Items.SelectedIndex() == 1 && strcmp(pMain->Items.SelectedText(), "two") == 0, "the list");
	Check(pMain->Box.Checked(), "the check box");
	//Members of the classes of the application come after those of the library: a class of another size would have overwritten them.
	Check(pMain->uValue == 1415 && pMain->Drawing.uValue == 1234 && pMain->Input.uValue == 5678 && pMain->Items.uValue == 91011
		&& pMain->Frame.uValue == 1213, "members of derived classes");
	delete pMain;
	printf("FrozenForms: %s\n", iFailed ? "failed" : "passed");
	return iFailed;
}
