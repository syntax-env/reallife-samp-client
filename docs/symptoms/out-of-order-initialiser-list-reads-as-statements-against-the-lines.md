# Constructor stores against the line table: an empty body and an initialiser list written out of order

Family: 4.3

**Symptom:** a constructor only matches with statements in an order the line table contradicts: the bitfields' load and store are on lines 34-36, after the pointers' memset on 29, but they have to run first (arm64 even stores them before the `memset` call). Moving them after the NULL stores stops MemCpyOpt short of one memset. Look at the last rows: the body's `{` (arm64's prologue row, `48:0`) and `}` (`49:1`) are adjacent and every member's line comes before them.

**Try:** the body is empty and the lines are a mem-initializer list, which runs in declaration order whatever order it's written in, so its line numbers needn't rise with the code. `CCollisionData::CCollisionData` (`ColModel.cpp`, declared on 23: `: ...` on 24-36, `{` on 48). A MemCpyOpt memset takes the line of its run's *second* store, and its start pointer's `add` keeps the first store's GEP's line: that gave `m_pSphereArray` 25, `m_nNoOfBoxes` 28, `m_pBoxArray` 29, each count beside its array.
