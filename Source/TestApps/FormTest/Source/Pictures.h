////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMTEST_PICTURES_H_
#define _FORMTEST_PICTURES_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The third test form of FORMTEST: the Picture control and the Imaging library. Open... (or a path after formtest)
        loads a PNG into the large picture, and the size mode, border, enabled state and background can be changed to
        see how it is drawn and blended. On the right, one Image that is made in code, with soft transparent edges, is
        shared by three pictures of different sizes. What happens is printed, for the serial log.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/sprintf.H"
#include "PicturesFormDesign.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define ORB_SIZE		64

class PicturesForm : public PicturesFormDesign {
public:
	PicturesForm(void)
	{

		const Rect rContent = this->ContentRect();
		const int iTop = rContent.iY + 8;

		const int iPictureTop = iTop + 36;

		//One image, made here, in three pictures: as it is, half, and a quarter of its size.
		this->MakeOrb();
		const int iRight = rContent.iWidth - 88;
		this->Orbs[0].SetBounds(iRight, iPictureTop, ORB_SIZE + 12, ORB_SIZE + 12);
		this->Orbs[0].SetSizeMode(PICTURE_CENTER);
		this->Orbs[1].SetBounds(iRight + 22, iPictureTop + 88, ORB_SIZE / 2, ORB_SIZE / 2);
		this->Orbs[1].SetSizeMode(PICTURE_ZOOM);
		this->Orbs[2].SetBounds(iRight + 30, iPictureTop + 132, ORB_SIZE / 4, ORB_SIZE / 4);
		this->Orbs[2].SetSizeMode(PICTURE_STRETCH);
		for(int iOrb = 0; iOrb < 3; iOrb++)
		{
			this->Orbs[iOrb].SetImage(&this->Orb);
			this->Orbs[iOrb].SetAnchor(ANCHOR_TOP | ANCHOR_RIGHT);
			this->Add(&this->Orbs[iOrb]);
		}
	}

	//Loads a file into the large picture, and says how it went.
	void LoadFile(const char *sPath)
	{
		const uint uStart = GetTickCount();
		const bool bLoaded = this->Large.Load(sPath);
		const uint uTime = GetTickCount() - uStart;
		char sText[APPLICATION_MAX_PATH + 80];
		if(bLoaded)
		{
			snprintf(sText, sizeof(sText), "%s: %d x %d, loaded in %u ms", sPath,
				this->Large.GetImage()->Width(), this->Large.GetImage()->Height(), uTime);
		}
		else
		{
			snprintf(sText, sizeof(sText), "%s: %s", sPath, this->Large.LoadErrorText());
		}
		this->Status.SetText(sText);
		printf("FormTest %u: picture %s\n", GetProcessId(), sText);
	}

private:
	//A blue ball with a light spot, opaque in the middle and fading out at the edge, so that it displays the blending.
	void MakeOrb(void)
	{
		this->Orb.Create(ORB_SIZE, ORB_SIZE);
		const int iCenter = ORB_SIZE / 2;
		for(int iY = 0; iY < ORB_SIZE; iY++)
		{
			for(int iX = 0; iX < ORB_SIZE; iX++)
			{
				const int iDistance = (iX - iCenter) * (iX - iCenter) + (iY - iCenter) * (iY - iCenter);
				const int iRadius = iCenter * iCenter;
				if(iDistance >= iRadius)
				{
					continue;
				}
				const int iAlpha = (iDistance < iRadius / 2) ? 255 : 255 * 2 * (iRadius - iDistance) / iRadius;
				const int iLight = (iX - iCenter / 2) * (iX - iCenter / 2) + (iY - iCenter / 2) * (iY - iCenter / 2);
				const int iShine = (iLight < iRadius / 4) ? 200 - (iLight * 800 / iRadius) : 0;
				const int iRed = 20 + iShine;
				const int iGreen = 90 + iShine;
				const int iBlue = 200 + iShine / 4;
				this->Orb.SetPixel(iX, iY, ARGB(iAlpha, (iRed > 255) ? 255 : iRed, (iGreen > 255) ? 255 : iGreen,
					(iBlue > 255) ? 255 : iBlue));
			}
		}
	}

	void OnOpen(Component *pSender)
	{
		OpenFileDialog Dialog;
		if(Dialog.ShowDialog(this) == DIALOG_OK)
		{
			this->LoadFile(Dialog.FileName());
		}
	}

	void OnMode(Component *pSender)
	{
		this->Large.SetSizeMode((uint)this->Mode.SelectedIndex());
		printf("FormTest %u: picture mode %d\n", GetProcessId(), this->Mode.SelectedIndex());
	}

	void OnBack(Component *pSender)
	{
		const uint uColors[3] = {COLOR_PARENT, COLOR_CONTENT, RGB(40, 40, 48)};
		for(int iOrb = 0; iOrb < 3; iOrb++)
		{
			this->Orbs[iOrb].SetBackColor(uColors[this->Back.SelectedIndex()]);
		}
		this->Large.SetBackColor(uColors[this->Back.SelectedIndex()]);
	}

	void OnBorder(Component *pSender)
	{
		this->Large.SetBorder(this->ShowBorder.Checked());
	}

	void OnEnable(Component *pSender)
	{
		this->Large.SetEnabled(this->Enable.Checked());
		for(int iOrb = 0; iOrb < 3; iOrb++)
		{
			this->Orbs[iOrb].SetEnabled(this->Enable.Checked());
		}
	}

	Image Orb;
	Picture Orbs[3];
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
