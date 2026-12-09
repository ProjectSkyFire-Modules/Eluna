#ifndef ELUNA_SKYFIRE_OBJECT_GUID_H
#define ELUNA_SKYFIRE_OBJECT_GUID_H
#include "ObjectDefines.h"
#include <string>
#include <functional>
class ElunaGuid
{
public:
    static const ElunaGuid Empty;
    ElunaGuid() = default;
    ElunaGuid(uint64 value) : value_(value) { }
    ElunaGuid(HighGuid high, uint32 entry, uint32 counter) : value_(MAKE_NEW_GUID(counter, entry, high)) { }
    template<HighGuid high> static ElunaGuid Create(uint32 counter) { return ElunaGuid(high, 0, counter); }
    template<HighGuid high> static ElunaGuid Create(uint32 entry, uint32 counter) { return ElunaGuid(high, entry, counter); }
    uint64 GetRawValue() const { return value_; }
    uint32 GetCounter() const { return GUID_LOPART(value_); }
    uint32 GetEntry() const { return GUID_ENPART(value_); }
    HighGuid GetHigh() const { return HighGuid(GUID_HIPART(value_)); }
    bool IsEmpty() const { return value_ == 0; }
    operator uint64() const { return value_; }
    std::string ToString() const { return std::to_string(value_); }
    bool operator==(ElunaGuid const& other) const { return value_ == other.value_; }
    bool operator!=(ElunaGuid const& other) const { return value_ != other.value_; }
    bool operator<(ElunaGuid const& other) const { return value_ < other.value_; }
private:
    uint64 value_ = 0;
};
inline const ElunaGuid ElunaGuid::Empty{};
namespace std { template<> struct hash<ElunaGuid> { size_t operator()(ElunaGuid guid) const { return hash<uint64>{}(guid.GetRawValue()); } }; }
#endif
