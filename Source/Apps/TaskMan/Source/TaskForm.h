////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _TASKMAN_TASKFORM_H_
#define _TASKMAN_TASKFORM_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    TaskForm: the form of TaskForm.form.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/FileTools/PropertyList.h"	//CountText()
#include "Common/STDLib.H"
#include "Common/sprintf.H"
#include "TaskFormDesign.h"
#include "Tasks.h"
#include "Resources.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SPEED_COUNT		3

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class TaskForm : public TaskFormDesign {
public:
	TaskForm(void);

protected:
	virtual bool OnClosing(void);

private:
	void Place(void);
	void OnResized(Component *pSender);
	void ShowSettings(void);
	void OnTick(Component *pSender);
	void ShowList(void);
	const TASK *Selected(void);
	void OnSelected(Component *pSender);
	void OnFront(Component *pSender);
	void OnEnd(Component *pSender);
	void OnSort(Component *pSender);
	void OnEachCpu(Component *pSender);
	void OnAll(Component *pSender);
	void OnSpeed(Component *pSender);
	void OnExit(Component *pSender);
	void OnAbout(Component *pSender);
	Tasks Running;
	LineChart EachCpu[TASKS_MAX_CPUS];
	MenuItem *pSpeedItems[SPEED_COUNT + 1];
	int iSpeed;
	bool bEachCpu;
	bool bAll;
	AppSettings Saved;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
