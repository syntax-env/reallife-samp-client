#pragma once

template <typename T0>
class EndianValue;  // not defined in the DWARF; guessed

#include <stddef.h>

class EndianBuffer;
template <typename T>
class EndianPointer;

// Types used here whose definition isn't in the DWARF: EndianValue<unsigned int>

typedef int int32;

typedef short int16;

typedef unsigned int uint32;

typedef unsigned short uint16;

typedef signed char int8;

typedef unsigned char uint8;

inline int8 GetEndianBitfield(uint8 bf, uint8 mask, uint8 index)
{
    return (bf >> index) & mask;
}

class EndianBuffer
{
    uint8 *data;
    size_t size;
public:
    // inline: the original has no out-of-line copy, and CGenericGameStorage::ms_WorkBuffer needs no static
    // initialiser; that it zeroes both members is unconfirmed
    EndianBuffer()
        : data(NULL),
          size(0)
    {
    }
    void Reset()
    {
        data = NULL;
        size = 0;
    }
    void Initialize(uint8 *data, size_t size)
    {
        this->data = data;
        this->size = size;
    }
    EndianBuffer *operator&() const;
    template <typename T>
    T Get(size_t offset)
    {
        T result = *(T *)(data + offset);
        return result;
    }
    unsigned char Get(size_t);
    template <typename T>
    EndianPointer<T> GetPointer(int offset);  // defined after EndianPointer
    template <typename T>
    friend class EndianPointer;
};

template <typename T>
class EndianPointer
{
    EndianBuffer buffer;
    int offset;
public:
    EndianPointer(EndianBuffer &buffer, int offset)
        : buffer(buffer),
          offset(offset)
    {
    }
    EndianValue<T> operator*();
    void Set(const T &value) { *(T *)(buffer.data + offset) = value; }
    T Get();
    uint8 *ToRawPointer();
    void operator+=(const int &);
    void operator++();
};

template <typename T>
inline EndianPointer<T> EndianBuffer::GetPointer(int offset)
{
    EndianPointer<T> result(*this, offset);
    return result;
}
