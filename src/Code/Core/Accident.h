#pragma once

class CPed;
class CVector;

class CAccident
{
public:
    CPed *m_pInjuredPed;
    bool m_bBeingDealtWith;
    bool m_bHealed;
    // the DWARF also declares CAccident() and ~CAccident(), but no unit defines or calls them and CAccidentManager's
    // array is built without them: declaring them here would make it call them (a defaulted one stays trivial)
    CAccident() = default;
    // inline: CTaskComplexTreatAccident::CreateTask and CTaskSimpleGiveCPR::CreateTask (savegame_overlay.cpp) inline
    // it into new CAccident(pPed)
    CAccident(CPed *pInjuredPed)
        : m_pInjuredPed(pInjuredPed),
          m_bBeingDealtWith(false),
          m_bHealed(false)
    {
    }
    bool IsFree() const;
};

class CAccidentManager
{
    friend CAccidentManager *GetAccidentManager();

    // the DWARF's anonymous enum in the class (accident.h:49)
    enum
    {
        MAX_NUM_ACCIDENTS = 16,
    };

    CAccident m_accidents[MAX_NUM_ACCIDENTS];
public:
    ~CAccidentManager();
    void ReportAccident(CPed *pInjuredPed);
    int ComputeNoOfFreeAccidents() const;
    CAccident *GetNearestFreeAccident(const CVector &vPos, bool bCorpseMustHaveHead);
    CAccident *GetNearestFreeAccidentExceptThisOne(const CVector &vPos, CAccident *exclude, bool bCorpseMustHaveHead);
private:
    CAccidentManager();
};

// defined in accident.cpp
CAccidentManager *GetAccidentManager();
