///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_ANIMATIONVIEW_CPP_
#define _FORMS_ANIMATIONVIEW_CPP_
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of AnimationView.h.
*/
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "AnimationView.h"

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

AnimationView::AnimationView(void)
{
	this->iWidth = 64;
	this->iHeight = 64;
	this->pImage = NULL;
	this->iFrameWidth = 0;
	this->iFrame = 0;
	this->bRunning = true;
	this->Clock.SetInterval(100);
	this->Clock.Tick.Add(this, &AnimationView::OnTick);
}

void AnimationView::SetImage(const Image *pImage)
{
	this->pImage = pImage;
	this->iFrame = 0;
	this->Update();
}

void AnimationView::SetFrameWidth(int iWidth)
{
	this->iFrameWidth = iWidth;
	this->iFrame = 0;
	this->Update();
}

int AnimationView::FrameWidth(void)
{
	if(!this->pImage)
	{
		return 0;
	}
	return (this->iFrameWidth > 0) ? this->iFrameWidth : (int)this->pImage->Height();
}

void AnimationView::SetInterval(uint uMilliseconds)
{
	this->Clock.SetInterval(uMilliseconds);
}

void AnimationView::SetRunning(bool bRunning)
{
	this->bRunning = bRunning;
	this->Update();
}

void AnimationView::Update(void)
{
	if(this->bRunning && this->pImage)
	{
		this->Clock.Start();
	}
	else{
		this->Clock.Stop();
	}
	this->Invalidate();
}

void AnimationView::OnPaint(Painter *pPainter)
{
	const int iFrame = this->FrameWidth();
	Control::OnPaint(pPainter);
	if(iFrame)
	{
		const int iHeight = (int)this->pImage->Height();
		pPainter->DrawImage(Rect((this->iWidth - iFrame) / 2, (this->iHeight - iHeight) / 2, iFrame, iHeight), this->pImage,
			Rect(this->iFrame * iFrame, 0, iFrame, iHeight));
	}
}

void AnimationView::OnTick(Component *pSender)
{
	const int iFrame = this->FrameWidth();
	const int iCount = iFrame ? (int)this->pImage->Width() / iFrame : 0;
	if(iCount > 0)
	{
		this->iFrame = (this->iFrame + 1) % iCount;
		this->Invalidate();
	}
}

void AnimationView::ReservedAnimationView1(void)
{
}

void AnimationView::ReservedAnimationView2(void)
{
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
