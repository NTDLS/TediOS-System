////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DESKTOP_SWITCHERFORM_H_
#define _DESKTOP_SWITCHERFORM_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Alt+Tab: pictures of all forms next to each other like on a carousel, the chosen one large in the middle. Each Tab turns it to the next form, with
        Shift to the one before, and so do the arrow keys and the wheel. Releasing Alt, Enter or a click on a picture activates that form, Esc does
        nothing. The pictures are made when it opens.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/Forms/Forms.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SWITCHER_MAX_FORMS	32

class SwitcherForm : public Form {
public:
	SwitcherForm(void);

	bool HandleKey(const KEYPRESS *pKey);	//A key of the desktop. False if it is not for this form.

protected:
	virtual void OnPaint(Painter *pPainter);
	virtual void OnMouseDown(const MOUSEEVENT *pMouse);
	virtual bool OnMouseWheel(const MOUSEEVENT *pMouse);
	virtual void OnClosed(void);

private:
	struct CARD {
		uint uForm;
		char sTitle[FORM_TITLE_SIZE];
		Image Icon;							//Empty if it has none.
		Image Picture;						//Small. Empty when there was no memory for it.
		int iWidth;							//Of the card in the middle.
		int iHeight;
		Rect rShown;						//Where it is now, empty if it can not be seen.
	};

	void Open(bool bBack);
	bool FindForms(bool *pCurrent);			//False if there are none. *pCurrent: the first one is the one that is used now.
	void MakePicture(CARD *pCard, const SYSFORMINFO *pInfo);
	void Turn(int iCards);
	void Choose(uint uCard);
	uint Chosen(void);
	float DistanceOf(uint uCard);			//From the middle, in cards. Negative at the left.
	void DrawCard(CARD *pCard, float fDistance);
	void OnTurn(Component *pSender);

	CARD Cards[SWITCHER_MAX_FORMS];
	uint uCards;
	int iTarget;							//The card that goes to the middle. It goes on counting after a full turn.
	float fPosition;						//The one that is there now.
	Image Canvas;							//What OnPaint() displays.
	Timer Turner;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
