#pragma once

#include "../Core/SArray.h"

class CEvent;
class CPed;
class CTask;

class CTaskManager
{
public:
    // the primary task slots: the DWARF's anonymous enum of TaskManager.h (line 33)
    enum
    {
        TASK_PRIORITY_PHYSICAL_RESPONSE = 0,
        TASK_PRIORITY_EVENT_RESPONSE_TEMP,
        TASK_PRIORITY_EVENT_RESPONSE_NONTEMP,
        TASK_PRIORITY_PRIMARY,
        TASK_PRIORITY_DEFAULT,
        TASK_PRIORITY_MAX
    };

    // the secondary task slots: the DWARF's anonymous enum of TaskManager.h (line 45)
    enum
    {
        TASK_SECONDARY_ATTACK = 0,
        TASK_SECONDARY_DUCK,
        TASK_SECONDARY_SAY,
        TASK_SECONDARY_FACIAL_COMPLEX,
        TASK_SECONDARY_PARTIAL_ANIM,
        TASK_SECONDARY_IK,
        TASK_SECONDARY_MAX
    };

private:
    CTask *m_tasks[TASK_PRIORITY_MAX];
    CTask *m_tasksSecondary[TASK_SECONDARY_MAX];
    CPed *m_pPed;
public:
    CTaskManager(CPed *);
    ~CTaskManager();
    void SetTask(CTask *pTask, const int iPriority, const bool bForceNewTask);
    CTask *GetTask(const int iTaskPriority) const { return m_tasks[iTaskPriority]; }
    CTask *GetActiveTask() const;
    CTask *GetSimplestActiveTask() const;
    CTask *GetSimplestTask(const int iPriority) const;
    CTask *FindActiveTaskByType(const int iTaskType) const;
    CTask *FindTaskByType(const int iPriority, const int iTaskType) const;
    void SetTaskSecondary(CTask *pTaskSecondary, const int iType);
    CTask *GetTaskSecondary(const int iType) const;
    bool HasTaskSecondary(const CTask *pTaskSecondary) const;
    void ClearTaskEventResponse();
    void ManageTasks();
    void Flush();
    void FlushImmediately();
    int CountTasks(SArray<CTask *> &) const;
    int CountEvents() const;
    void DeleteTaskOnServerMachine(CTask *);
    static CTask *GetSimplestTask(CTask *pTask);
    void StopTimers(const CEvent *pEvent);
private:
    void AddSubTasks(CTask *pTask);
    void SetNextSubTask(CTask *pTask);
    void ParentsControlChildren(CTask *pTask);
    static void CountTasks(CTask *, int &, SArray<CTask *> &);
    static void CountEvents(CTask *, int &);
};
