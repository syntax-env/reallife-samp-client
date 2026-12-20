// Flag-verification sample: virtual functions, vtables and class-specific operator new/delete, using
// CTaskSimpleNone (Tasks/TaskTypes/TaskSimpleNone.h, all inline). Not the final source layout. Check with:
//   tools/cc.sh experiments/flags/TaskSimpleNone.cpp build/obj/experiments/TaskSimpleNone.o
//   python tools/funcdiff.py lib/armeabi-v7a/libGTASA.so build/obj/experiments/TaskSimpleNone.o
#include <stddef.h>

class CPed;
class CEvent;

enum eTaskType { TASK_SIMPLE_NONE = 200 };

class CTask
{
public:
    enum eAbortPriority { ABORT_PRIORITY_LEISURE, ABORT_PRIORITY_URGENT, ABORT_PRIORITY_IMMEDIATE };

    CTask *m_pParentTask;

    CTask() : m_pParentTask(NULL) {}
    virtual ~CTask();
    virtual CTask *Clone() const = 0;
    virtual CTask *GetSubTask() const = 0;
    virtual bool IsSimpleTask() const = 0;
    virtual int GetTaskType() const = 0;
    virtual void StopTimer(const CEvent *event) {}
    virtual bool MakeAbortable(CPed *ped, int priority, const CEvent *event) = 0;

    static void *operator new(size_t size);
    static void operator delete(void *ptr);
};

class CTaskSimple : public CTask
{
public:
    CTaskSimple();
    ~CTaskSimple();
    virtual CTask *GetSubTask() const { return NULL; }
    virtual bool IsSimpleTask() const { return true; }
    virtual bool ProcessPed(CPed *ped) = 0;
    virtual bool SetPedPosition(CPed *ped) { return false; }
};

class CTaskSimpleNone : public CTaskSimple
{
public:
    CTaskSimpleNone() {}
    virtual CTask *Clone() const { return new CTaskSimpleNone; }
    virtual int GetTaskType() const { return TASK_SIMPLE_NONE; }
    virtual bool MakeAbortable(CPed *ped, int priority, const CEvent *event) { return true; }
    virtual bool ProcessPed(CPed *ped) { return true; }
};

// Forces the vtable and its inline functions to be emitted, as any user of the task would.
CTask *CreateTaskSimpleNone()
{
    return new CTaskSimpleNone;
}
