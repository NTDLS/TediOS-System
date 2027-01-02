///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_ANIMATIONVIEW_H_
#define _FORMS_ANIMATIONVIEW_H_
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    AnimationView: plays a picture that has the frames of an animation side by side, in the middle of the control.

            this->Busy.SetBounds(16, 16, 245, 47);
            this->Busy.SetImage(Resources::Copying.GetImage());
            this->Busy.SetFrameWidth(245);
            this->Add(&this->Busy);

    It runs from the start, over and over. SetRunning(false) keeps the frame that it is at.
*/
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Control.h"
#include "Timer.h"

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class Image;

class AnimationView : public Control {
public:
	virtual const char *TypeName(void) { return "AnimationView"; }
	AnimationView(void);

	void SetImage(const Image *pImage);			//All frames. Not owned: it has to stay. NULL for none. Starts at the first frame.
	void SetFrameWidth(int iWidth);				//Of one frame. 0, the default: as wide as the picture is high.
	int FrameWidth(void);						//What is used, 0 without a picture.
	void SetInterval(uint uMilliseconds);		//Between two frames, 100 by default.
	uint Interval(void) { return this->Clock.Interval(); }
	void SetRunning(bool bRunning);				//true by default.
	bool Running(void) { return this->bRunning; }

protected:
	virtual void OnPaint(Painter *pPainter);

private:
	void Update(void);							//The timer only runs when there is something to play.
	void OnTick(Component *pSender);

	Timer Clock;
	const Image *pImage;
	int iFrameWidth;
	int iFrame;
	bool bRunning;

protected:
	//Room for new virtual functions, see Documentation\Kernel\Compatibility.md.
	virtual void ReservedAnimationView1(void);
	virtual void ReservedAnimationView2(void);

private:
	void *pReserved[4];	//Room for new members, see Documentation\Kernel\Compatibility.md.
};

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
