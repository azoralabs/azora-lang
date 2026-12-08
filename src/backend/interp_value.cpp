// See interp_value.h.
#include "backend/interp_value.h"

#include "base/numbers.h"
#include "base/text.h"

#include <cmath>
#include <cstring>
#include <limits>

namespace azora::interp {

// -- Construction ------------------------------------------------------------------------

Value nullValue() { return Value{}; }
Value unitValue() { return Value{UnitValue{}}; }
Value longValue(int64_t value) { return Value{value}; }
Value doubleValue(double value) { return Value{value}; }
Value floatValue(float value) { return Value{value}; }
Value boolValue(bool value) { return Value{value}; }
Value charValue(int32_t code) { return Value{CharValue{code}}; }
Value stringValue(std::string text) { return Value{std::make_shared<const std::string>(std::move(text))}; }
Value wideValue(WideInt value) { return Value{std::make_shared<const WideInt>(std::move(value))}; }
Value listValue(std::shared_ptr<ValueList> list) { return Value{std::move(list)}; }
Value listValue(std::vector<Value> items) {
    auto list = std::make_shared<ValueList>();
    list->items = std::move(items);
    return Value{std::move(list)};
}
Value mapValue(std::shared_ptr<ValueMap> map) { return Value{std::move(map)}; }
Value closureValue(std::shared_ptr<Closure> closure) { return Value{std::move(closure)}; }
Value taskValue(std::shared_ptr<TaskHandle> task) { return Value{std::move(task)}; }
Value pointerValue(std::shared_ptr<Pointer> pointer) { return Value{std::move(pointer)}; }
Value refCellValue(std::shared_ptr<RefCell> cell) { return Value{std::move(cell)}; }
Value reactiveValue(std::shared_ptr<ReactiveBinding> binding) { return Value{std::move(binding)}; }
Value lazyValue(std::shared_ptr<LazyBinding> binding) { return Value{std::move(binding)}; }

// -- Failures ----------------------------------------------------------------------------

const char* throwableClassName(Throwable kind) {
    switch (kind) {
        case Throwable::Thrown: return "org.azora.lang.backend.IrInterpreter$AzoraThrownException";
        case Throwable::Panic: return "org.azora.lang.backend.IrInterpreter$AzoraPanicException";
        case Throwable::IllegalState: return "java.lang.IllegalStateException";
        case Throwable::IllegalArgument: return "java.lang.IllegalArgumentException";
        case Throwable::ClassCast: return "java.lang.ClassCastException";
        case Throwable::NullPointer: return "java.lang.NullPointerException";
        case Throwable::IndexOutOfBounds: return "java.lang.IndexOutOfBoundsException";
        case Throwable::NoSuchElement: return "java.util.NoSuchElementException";
        case Throwable::Arithmetic: return "java.lang.ArithmeticException";
        case Throwable::ConcurrentModification: return "java.util.ConcurrentModificationException";
        case Throwable::NumberFormat: return "java.lang.NumberFormatException";
        case Throwable::Cancellation: return "kotlinx.coroutines.JobCancellationException";
        case Throwable::StackOverflow: return "java.lang.StackOverflowError";
    }
    return "java.lang.RuntimeException";
}

std::string InterpError::messageOrName() const { return message ? *message : describe(); }

std::string InterpError::describe() const {
    std::string text = throwableClassName(kind);
    if (message) text += ": " + *message;
    return text;
}

void raise(Throwable kind, std::string message) { throw InterpError{kind, std::move(message), {}}; }

void raiseState(std::string message) { raise(Throwable::IllegalState, std::move(message)); }

void raiseThrown(Value value) {
    InterpError error{Throwable::Thrown, std::nullopt, value};
    if (!value.isNull()) error.message = valueText(value);
    throw error;
}

void raisePanic(const std::string& message) { raise(Throwable::Panic, "panic: " + message); }

namespace {

/** The runtime class a value has, and whether the platform's own loader holds it. */
std::pair<const char*, bool> runtimeClass(const Value& value) {
    switch (value.kind()) {
        case ValueKind::Null: return {"null", true};
        case ValueKind::Unit: return {"kotlin.Unit", false};
        case ValueKind::Long: return {"java.lang.Long", true};
        case ValueKind::Double: return {"java.lang.Double", true};
        case ValueKind::Float: return {"java.lang.Float", true};
        case ValueKind::Bool: return {"java.lang.Boolean", true};
        case ValueKind::Char: return {"org.azora.lang.backend.AzoraChar", false};
        case ValueKind::String: return {"java.lang.String", true};
        case ValueKind::Wide: return {"org.azora.lang.backend.WideInt", false};
        case ValueKind::List: return {"java.util.ArrayList", true};
        case ValueKind::Map: return {"java.util.LinkedHashMap", true};
        case ValueKind::Closure: return {"org.azora.lang.backend.IrInterpreter$Closure", false};
        case ValueKind::Task: return {"org.azora.lang.backend.IrInterpreter$TaskHandle", false};
        case ValueKind::Pointer: return {"org.azora.lang.backend.IrInterpreter$Pointer", false};
        case ValueKind::RefCell: return {"org.azora.lang.backend.IrInterpreter$RefCell", false};
        case ValueKind::Reactive: return {"org.azora.lang.backend.IrInterpreter$ReactiveBinding", false};
        case ValueKind::Lazy: return {"org.azora.lang.backend.IrInterpreter$LazyBinding", false};
    }
    return {"java.lang.Object", true};
}

struct ExpectedClass {
    const char* jvm;
    bool platform;
    const char* declared;
};

ExpectedClass expectedClass(Expected expected) {
    switch (expected) {
        case Expected::Long: return {"java.lang.Long", true, "kotlin.Long"};
        case Expected::Double: return {"java.lang.Double", true, "kotlin.Double"};
        case Expected::Bool: return {"java.lang.Boolean", true, "kotlin.Boolean"};
        case Expected::String: return {"java.lang.String", true, "kotlin.String"};
        case Expected::Char: return {"org.azora.lang.backend.AzoraChar", false, "org.azora.lang.backend.AzoraChar"};
        case Expected::Number: return {"java.lang.Number", true, "kotlin.Number"};
        case Expected::List: return {"java.util.List", true, "kotlin.collections.MutableList<kotlin.Any?>"};
        case Expected::ElementList: return {"java.util.List", true, "kotlin.collections.List<kotlin.Any?>"};
        case Expected::Map: return {"java.util.Map", true, "kotlin.collections.MutableMap<kotlin.String, kotlin.Any?>"};
        case Expected::Pointer:
            return {"org.azora.lang.backend.IrInterpreter$Pointer", false, "org.azora.lang.backend.IrInterpreter.Pointer"};
    }
    return {"java.lang.Object", true, "kotlin.Any"};
}

std::string loaderText(bool platform) {
    return platform ? "module java.base of loader 'bootstrap'" : "unnamed module of loader 'app'";
}

}  // namespace

void raiseCast(const Value& value, Expected expected) {
    ExpectedClass target = expectedClass(expected);
    if (value.isNull()) raise(Throwable::NullPointer, std::string("null cannot be cast to non-null type ") + target.declared);
    auto [actual, platform] = runtimeClass(value);
    std::string message = std::string("class ") + actual + " cannot be cast to class " + target.jvm + " (";
    if (platform == target.platform) {
        message += std::string(actual) + " and " + target.jvm + " are in " + loaderText(platform) + ")";
    } else {
        message += std::string(actual) + " is in " + loaderText(platform) + "; " + target.jvm + " is in " +
                   loaderText(target.platform) + ")";
    }
    raise(Throwable::ClassCast, message);
}

int64_t expectLong(const Value& value) {
    if (value.kind() != ValueKind::Long) raiseCast(value, Expected::Long);
    return value.asLong();
}

double expectDouble(const Value& value) {
    if (value.kind() != ValueKind::Double) raiseCast(value, Expected::Double);
    return value.asDouble();
}

bool expectBool(const Value& value) {
    if (value.kind() != ValueKind::Bool) raiseCast(value, Expected::Bool);
    return value.asBool();
}

const std::string& expectString(const Value& value) {
    if (value.kind() != ValueKind::String) raiseCast(value, Expected::String);
    return value.asString();
}

int32_t expectChar(const Value& value) {
    if (value.kind() != ValueKind::Char) raiseCast(value, Expected::Char);
    return value.asChar();
}

const std::shared_ptr<ValueList>& expectList(const Value& value) {
    if (value.kind() != ValueKind::List) raiseCast(value, Expected::List);
    return value.asList();
}

const std::shared_ptr<ValueMap>& expectMap(const Value& value) {
    if (value.kind() != ValueKind::Map) raiseCast(value, Expected::Map);
    return value.asMap();
}

const std::shared_ptr<Pointer>& expectPointer(const Value& value) {
    if (value.kind() != ValueKind::Pointer) raiseCast(value, Expected::Pointer);
    return value.asPointer();
}

// -- Lists -------------------------------------------------------------------------------

namespace {

[[noreturn]] void indexFailure(int64_t index, int32_t length) {
    raise(Throwable::IndexOutOfBounds, "Index " + str((long long)index) + " out of bounds for length " + str(length));
}

}  // namespace

void ValueList::add(Value value) {
    modCount++;
    items.push_back(std::move(value));
}

void ValueList::insert(int32_t index, Value value) {
    if (index < 0 || index > size()) {
        raise(Throwable::IndexOutOfBounds, "Index: " + str(index) + ", Size: " + str(size()));
    }
    modCount++;
    items.insert(items.begin() + index, std::move(value));
}

Value ValueList::removeAt(int32_t index) {
    if (index < 0 || index >= size()) indexFailure(index, size());
    modCount++;
    Value removed = std::move(items[(size_t)index]);
    items.erase(items.begin() + index);
    return removed;
}

bool ValueList::remove(const Value& value) {
    int32_t at = indexOf(value);
    if (at < 0) return false;
    modCount++;
    items.erase(items.begin() + at);
    return true;
}

void ValueList::clear() {
    modCount++;
    items.clear();
}

const Value& ValueList::get(int32_t index) const {
    if (index < 0 || index >= size()) indexFailure(index, size());
    return items[(size_t)index];
}

Value ValueList::set(int32_t index, Value value) {
    if (index < 0 || index >= size()) indexFailure(index, size());
    Value previous = std::move(items[(size_t)index]);
    items[(size_t)index] = std::move(value);
    return previous;
}

bool ValueList::contains(const Value& value) const { return indexOf(value) >= 0; }

int32_t ValueList::indexOf(const Value& value) const {
    for (size_t i = 0; i < items.size(); i++) {
        if (valueEquals(value, items[i])) return (int32_t)i;
    }
    return -1;
}

// -- Maps --------------------------------------------------------------------------------

namespace {

/** The size above which a map keeps a hash index rather than searching its entries. */
constexpr int32_t INDEXED = 12;

bool isStringKey(const Value& key, std::string_view name) {
    return key.kind() == ValueKind::String && key.asString() == name;
}

}  // namespace

int32_t ValueMap::indexOf(const Value& key) const {
    if (!index.empty()) {
        auto range = index.equal_range(valueHash(key));
        for (auto it = range.first; it != range.second; ++it) {
            if (valueEquals(key, entries[(size_t)it->second].first)) return it->second;
        }
        return -1;
    }
    for (size_t i = 0; i < entries.size(); i++) {
        if (valueEquals(key, entries[i].first)) return (int32_t)i;
    }
    return -1;
}

int32_t ValueMap::indexOfString(std::string_view name) const {
    if (!index.empty()) {
        auto range = index.equal_range(stringHash(name));
        for (auto it = range.first; it != range.second; ++it) {
            if (isStringKey(entries[(size_t)it->second].first, name)) return it->second;
        }
        return -1;
    }
    for (size_t i = 0; i < entries.size(); i++) {
        if (isStringKey(entries[i].first, name)) return (int32_t)i;
    }
    return -1;
}

void ValueMap::reindex() {
    index.clear();
    for (size_t i = 0; i < entries.size(); i++) index.emplace(valueHash(entries[i].first), (int32_t)i);
}

const Value* ValueMap::find(const Value& key) const {
    int32_t at = indexOf(key);
    return at < 0 ? nullptr : &entries[(size_t)at].second;
}

const Value* ValueMap::findString(std::string_view name) const {
    int32_t at = indexOfString(name);
    return at < 0 ? nullptr : &entries[(size_t)at].second;
}

Value* ValueMap::findString(std::string_view name) {
    int32_t at = indexOfString(name);
    return at < 0 ? nullptr : &entries[(size_t)at].second;
}

Value ValueMap::get(const Value& key) const {
    const Value* found = find(key);
    return found ? *found : Value{};
}

Value ValueMap::getString(std::string_view name) const {
    const Value* found = findString(name);
    return found ? *found : Value{};
}

void ValueMap::put(const Value& key, Value value) {
    int32_t at = indexOf(key);
    if (at >= 0) {
        entries[(size_t)at].second = std::move(value);
        return;
    }
    entries.emplace_back(key, std::move(value));
    if (!index.empty()) {
        index.emplace(valueHash(key), size() - 1);
    } else if (size() > INDEXED) {
        reindex();
    }
}

void ValueMap::putString(std::string_view name, Value value) {
    Value* found = findString(name);
    if (found) {
        *found = std::move(value);
        return;
    }
    put(stringValue(std::string(name)), std::move(value));
}

void ValueMap::clear() {
    entries.clear();
    index.clear();
}

std::optional<std::string> ValueMap::typeName() const {
    const Value* type = findString("__type");
    if (type && type->kind() == ValueKind::String) return type->asString();
    return std::nullopt;
}

// -- Scopes ------------------------------------------------------------------------------

Value* Scope::find(std::string_view name) {
    for (auto& entry : entries) {
        if (entry.first == name) return &entry.second;
    }
    return nullptr;
}

const Value* Scope::find(std::string_view name) const {
    for (const auto& entry : entries) {
        if (entry.first == name) return &entry.second;
    }
    return nullptr;
}

void Scope::set(std::string_view name, Value value) {
    Value* found = find(name);
    if (found) {
        *found = std::move(value);
    } else {
        entries.emplace_back(std::string(name), std::move(value));
    }
}

void Scope::remove(std::string_view name) {
    for (size_t i = 0; i < entries.size(); i++) {
        if (entries[i].first == name) {
            entries.erase(entries.begin() + (std::ptrdiff_t)i);
            return;
        }
    }
}

// -- Pointers and cells ------------------------------------------------------------------

Value Pointer::value() const {
    if (index < 0 || index >= buffer->size()) return Value{};
    return buffer->items[(size_t)index];
}

void Pointer::setValue(Value value) { buffer->set(index, std::move(value)); }

void addCell(std::vector<CellRef>& cells, const CellRef& cell) {
    for (const CellRef& existing : cells) {
        if (existing == cell) return;
    }
    cells.push_back(cell);
}

// -- Equality ----------------------------------------------------------------------------

namespace {

uint64_t canonicalDoubleBits(double value) {
    if (std::isnan(value)) return 0x7ff8000000000000ULL;
    return doubleBits(value);
}

uint32_t canonicalFloatBits(float value) {
    if (std::isnan(value)) return 0x7fc00000U;
    return floatBits(value);
}

bool mapEquals(const ValueMap& a, const ValueMap& b) {
    if (&a == &b) return true;
    if (a.size() != b.size()) return false;
    for (const auto& [key, value] : a.entries) {
        const Value* other = b.find(key);
        if (value.isNull()) {
            if (!other || !other->isNull()) return false;
        } else if (!other || !valueEquals(value, *other)) {
            return false;
        }
    }
    return true;
}

bool listEquals(const ValueList& a, const ValueList& b) {
    if (&a == &b) return true;
    if (a.items.size() != b.items.size()) return false;
    for (size_t i = 0; i < a.items.size(); i++) {
        if (!valueEquals(a.items[i], b.items[i])) return false;
    }
    return true;
}

template <class T>
bool sameObject(const Value& a, const Value& b) {
    return std::get<std::shared_ptr<T>>(a.v) == std::get<std::shared_ptr<T>>(b.v);
}

}  // namespace

bool valueEquals(const Value& a, const Value& b) {
    if (a.kind() != b.kind()) return false;
    switch (a.kind()) {
        case ValueKind::Null:
        case ValueKind::Unit: return true;
        case ValueKind::Long: return a.asLong() == b.asLong();
        case ValueKind::Double: return canonicalDoubleBits(a.asDouble()) == canonicalDoubleBits(b.asDouble());
        case ValueKind::Float: return canonicalFloatBits(a.asFloat()) == canonicalFloatBits(b.asFloat());
        case ValueKind::Bool: return a.asBool() == b.asBool();
        case ValueKind::Char: return a.asChar() == b.asChar();
        case ValueKind::String: return a.asString() == b.asString();
        case ValueKind::Wide: return a.asWide().equals(b.asWide());
        case ValueKind::List: return listEquals(*a.asList(), *b.asList());
        case ValueKind::Map: return mapEquals(*a.asMap(), *b.asMap());
        case ValueKind::Pointer:
            return a.asPointer()->buffer == b.asPointer()->buffer && a.asPointer()->index == b.asPointer()->index;
        case ValueKind::Closure: return sameObject<Closure>(a, b);
        case ValueKind::Task: return sameObject<TaskHandle>(a, b);
        case ValueKind::RefCell: return sameObject<RefCell>(a, b);
        case ValueKind::Reactive: return sameObject<ReactiveBinding>(a, b);
        case ValueKind::Lazy: return sameObject<LazyBinding>(a, b);
    }
    return false;
}

// -- Hashing -----------------------------------------------------------------------------

namespace {

/** The identity hash of an object: 31 bits, as the platform's are. */
int32_t identityHash(const void* object) {
    uint64_t x = (uint64_t)(uintptr_t)object;
    x ^= x >> 33;
    x *= 0xff51afd7ed558ccdULL;
    x ^= x >> 33;
    return (int32_t)(x & 0x7fffffff);
}

int32_t listHash(const ValueList& list) {
    uint32_t h = 1;
    for (const Value& item : list.items) h = 31 * h + (uint32_t)valueHash(item);
    return (int32_t)h;
}

int32_t longHash(int64_t value) { return (int32_t)(value ^ (int64_t)((uint64_t)value >> 32)); }

}  // namespace

int32_t valueHash(const Value& value) {
    switch (value.kind()) {
        case ValueKind::Null: return 0;
        case ValueKind::Unit: return identityHash(&value);
        case ValueKind::Long: return longHash(value.asLong());
        case ValueKind::Double: return longHash((int64_t)canonicalDoubleBits(value.asDouble()));
        case ValueKind::Float: return (int32_t)canonicalFloatBits(value.asFloat());
        case ValueKind::Bool: return value.asBool() ? 1231 : 1237;
        case ValueKind::Char: return value.asChar();
        case ValueKind::String: return stringHash(value.asString());
        case ValueKind::Wide: {
            const WideInt& wide = value.asWide();
            uint32_t h = 1;
            for (int32_t limb : wide.limbs) h = 31 * h + (uint32_t)limb;
            return (int32_t)(31u * (uint32_t)wide.bits + h);
        }
        case ValueKind::List: return listHash(*value.asList());
        case ValueKind::Map: {
            uint32_t h = 0;
            for (const auto& [key, item] : value.asMap()->entries) h += (uint32_t)(valueHash(key) ^ valueHash(item));
            return (int32_t)h;
        }
        case ValueKind::Pointer: {
            const Pointer& pointer = *value.asPointer();
            return (int32_t)((uint32_t)listHash(*pointer.buffer) * 31u + (uint32_t)pointer.index);
        }
        case ValueKind::Closure: return identityHash(value.asClosure().get());
        case ValueKind::Task: return identityHash(value.asTask().get());
        case ValueKind::RefCell: return identityHash(value.asRefCell().get());
        case ValueKind::Reactive: return identityHash(value.asReactive().get());
        case ValueKind::Lazy: return identityHash(value.asLazy().get());
    }
    return 0;
}

// -- Text --------------------------------------------------------------------------------

std::string doubleString(double value) { return doubleText(value); }

std::string floatString(float value) { return floatText(value); }

double floatToDouble(float value) {
    if (std::isnan(value)) return std::numeric_limits<double>::quiet_NaN();
    if (std::isinf(value)) return value < 0 ? -std::numeric_limits<double>::infinity() : std::numeric_limits<double>::infinity();
    return parseDoubleLiteral(floatText(value));
}

namespace {

std::string hex(int32_t value) {
    static const char digits[] = "0123456789abcdef";
    uint32_t v = (uint32_t)value;
    if (v == 0) return "0";
    std::string out;
    while (v != 0) {
        out.insert(out.begin(), digits[v & 15]);
        v >>= 4;
    }
    return out;
}

std::string objectText(const char* name, int32_t hash) { return std::string(name) + "@" + hex(hash); }

void appendText(std::string& out, const Value& value, const void* container, const char* self);

void appendList(std::string& out, const ValueList& list) {
    out += '[';
    bool first = true;
    for (const Value& item : list.items) {
        if (!first) out += ", ";
        first = false;
        appendText(out, item, &list, "(this Collection)");
    }
    out += ']';
}

void appendMap(std::string& out, const ValueMap& map) {
    out += '{';
    bool first = true;
    for (const auto& [key, item] : map.entries) {
        if (!first) out += ", ";
        first = false;
        appendText(out, key, &map, "(this Map)");
        out += '=';
        appendText(out, item, &map, "(this Map)");
    }
    out += '}';
}

void appendText(std::string& out, const Value& value, const void* container, const char* self) {
    if (value.kind() == ValueKind::List && value.asList().get() == container) {
        out += self;
    } else if (value.kind() == ValueKind::Map && value.asMap().get() == container) {
        out += self;
    } else {
        out += valueText(value);
    }
}

}  // namespace

std::string valueText(const Value& value) {
    switch (value.kind()) {
        case ValueKind::Null: return "null";
        case ValueKind::Unit: return "kotlin.Unit";
        case ValueKind::Long: return str((long long)value.asLong());
        case ValueKind::Double: return doubleText(value.asDouble());
        case ValueKind::Float: return floatText(value.asFloat());
        case ValueKind::Bool: return value.asBool() ? "true" : "false";
        case ValueKind::Char: return codePointText(value.asChar());
        case ValueKind::String: return value.asString();
        case ValueKind::Wide: return value.asWide().toString();
        case ValueKind::List: {
            std::string out;
            appendList(out, *value.asList());
            return out;
        }
        case ValueKind::Map: {
            std::string out;
            appendMap(out, *value.asMap());
            return out;
        }
        case ValueKind::Closure:
            return objectText("org.azora.lang.backend.IrInterpreter$Closure", valueHash(value));
        case ValueKind::Task:
            return objectText("org.azora.lang.backend.IrInterpreter$TaskHandle", valueHash(value));
        case ValueKind::Pointer:
            return objectText("org.azora.lang.backend.IrInterpreter$Pointer", valueHash(value));
        case ValueKind::RefCell:
            return objectText("org.azora.lang.backend.IrInterpreter$RefCell", valueHash(value));
        case ValueKind::Reactive:
            return objectText("org.azora.lang.backend.IrInterpreter$ReactiveBinding", valueHash(value));
        case ValueKind::Lazy:
            return objectText("org.azora.lang.backend.IrInterpreter$LazyBinding", valueHash(value));
    }
    return "";
}

// -- Numbers -----------------------------------------------------------------------------

int64_t doubleToLong(double value) {
    if (std::isnan(value)) return 0;
    if (value >= 9223372036854775807.0) return std::numeric_limits<int64_t>::max();
    if (value <= -9223372036854775808.0) return std::numeric_limits<int64_t>::min();
    return (int64_t)value;
}

int32_t doubleToInt(double value) {
    if (std::isnan(value)) return 0;
    if (value >= 2147483647.0) return std::numeric_limits<int32_t>::max();
    if (value <= -2147483648.0) return std::numeric_limits<int32_t>::min();
    return (int32_t)value;
}

// -- Code points -------------------------------------------------------------------------

std::string codePointText(int32_t code) {
    std::u16string units;
    if (code < 0x10000) {
        units += (char16_t)((uint32_t)code & 0xFFFF);
    } else {
        uint32_t v = (uint32_t)code - 0x10000;
        units += (char16_t)((0xD800 + (v >> 10)) & 0xFFFF);
        units += (char16_t)((0xDC00 + (v & 0x3FF)) & 0xFFFF);
    }
    return encodeUtf8(units);
}

std::vector<int32_t> codePoints(std::string_view text) {
    std::u16string units = decodeWtf8(text);
    std::vector<int32_t> out;
    out.reserve(units.size());
    size_t i = 0;
    while (i < units.size()) {
        char16_t c = units[i];
        if (c >= 0xD800 && c <= 0xDBFF && i + 1 < units.size() && units[i + 1] >= 0xDC00 && units[i + 1] <= 0xDFFF) {
            out.push_back(0x10000 + ((c - 0xD800) << 10) + (units[i + 1] - 0xDC00));
            i += 2;
        } else {
            out.push_back(c);
            i += 1;
        }
    }
    return out;
}

int32_t codePointCount(std::string_view text) {
    // Every lead byte starts one code point: a 4-byte sequence is a pair, a
    // 3-byte surrogate form a lone unit, and either counts once.
    int32_t n = 0;
    for (unsigned char c : text) {
        if ((c & 0xC0) != 0x80) n++;
    }
    return n;
}

size_t codePointOffset(std::string_view text, int32_t index) {
    size_t i = 0;
    int32_t n = 0;
    while (n < index && i < text.size()) {
        i++;
        while (i < text.size() && ((unsigned char)text[i] & 0xC0) == 0x80) i++;
        n++;
    }
    return i;
}

std::string concatText(std::string_view a, std::string_view b) {
    // A lone high surrogate is ED A0..AF xx; a lone low one ED B0..BF xx.
    if (a.size() >= 3 && b.size() >= 3 && (unsigned char)a[a.size() - 3] == 0xED &&
        ((unsigned char)a[a.size() - 2] & 0xF0) == 0xA0 && (unsigned char)b[0] == 0xED &&
        ((unsigned char)b[1] & 0xF0) == 0xB0) {
        std::string joined(a);
        joined += b;
        return encodeUtf8(decodeWtf8(joined));
    }
    std::string joined;
    joined.reserve(a.size() + b.size());
    joined += a;
    joined += b;
    return joined;
}

int compareByCodePoint(std::string_view a, std::string_view b) {
    std::vector<int32_t> x = codePoints(a);
    std::vector<int32_t> y = codePoints(b);
    size_t n = x.size() < y.size() ? x.size() : y.size();
    for (size_t i = 0; i < n; i++) {
        if (x[i] != y[i]) return x[i] < y[i] ? -1 : 1;
    }
    return x.size() < y.size() ? -1 : (x.size() > y.size() ? 1 : 0);
}

}  // namespace azora::interp
