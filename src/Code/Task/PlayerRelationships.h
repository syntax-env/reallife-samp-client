#pragma once

#include "../Core/Endianness.h"

class CPed;

class CPlayerRelationshipRecord
{
public:
    const CPed *m_pPed;
    uint8 m_iType;
};

class CPlayerRelationshipRecorder
{
    // the DWARF's anonymous enum, PlayerRelationships.h:24
    enum
    {
        MAX_PLAYER_RELATIONSHIPS = 16,
    };
    CPlayerRelationshipRecord m_records[MAX_PLAYER_RELATIONSHIPS];
public:
    ~CPlayerRelationshipRecorder();
    void RecordRelationshipWithPlayer(const CPed *pPed);
    uint8 GetRelationshipWithPlayer(const CPed *pPed) const;
    void ClearRelationshipWithPlayer(const CPed *pPed);
    void Flush();
private:
    CPlayerRelationshipRecorder();
    void AddRelationship(const CPed *pPed, const int iType);

    friend CPlayerRelationshipRecorder *GetPlayerRelationshipRecorder();
};

CPlayerRelationshipRecorder *GetPlayerRelationshipRecorder();
