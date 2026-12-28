////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _IMAGEVIEW_IMAGEVIEWFORM_H_
#define _IMAGEVIEW_IMAGEVIEWFORM_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The form of ImageView: a menu bar, the picture in an ImageBox, and a status bar. The other pictures of the directory are looked up
        each time, so ones that come or go meanwhile are no problem.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "ImageViewFormDesign.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class ImageViewForm : public ImageViewFormDesign {
public:
	ImageViewForm(void);
	void Start(const char *sPath);		//"" for none.

private:
	void Load(const char *sPath);		//A complete path.
	void ShowOther(int iStep);			//The next picture of the directory (1) or the one before (-1), around the end.
	void UpdateStatus(void);

	void OnFileOpening(Component *pSender);
	void OnOpen(Component *pSender);
	void OnFilesDropped(Component *pSender);
	void OnPrevious(Component *pSender);
	void OnNext(Component *pSender);
	void OnEdit(Component *pSender);
	void OnExit(Component *pSender);
	void OnViewOpening(Component *pSender);
	void OnZoomIn(Component *pSender);
	void OnZoomOut(Component *pSender);
	void OnActual(Component *pSender);
	void OnFit(Component *pSender);
	void OnKeys(Component *pSender);
	void OnAbout(Component *pSender);
	void OnZoomChanged(Component *pSender);
	void OnActivated(Component *pSender);


	Image Shown;
	char sPath[APPLICATION_MAX_PATH];	//"" for none.
	SYSFILEINFO Loaded;				//Of the file when it was read, to see that it changed.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
