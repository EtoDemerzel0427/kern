"""Shows the types of Kern's standard library in lldb as what they hold.

    (lldb) command script import <kern>/lib/lldb/kern.py

or that line in ~/.lldbinit. Without it a std::vector shows its three
members: data_, size_ and capacity_. The debug information calls the
library std::kern (an inline namespace), so that lldb does not take these
types for those of libstdc++ or libc++.
"""

import lldb

CATEGORY = "kern"
SHOWN = 1 << 24  # more elements than this is not a container, but garbage


def member(value, *path):
    for name in path:
        value = value.GetChildMemberWithName(name)
    return value


def number(value, *path):
    return member(value, *path).GetValueAsUnsigned(0)


def element_at(value, name, address, kind):
    return value.CreateValueFromAddress(name, address, kind)


def text(value, address, size):
    """The characters at an address, quoted, or None if they cannot be read."""
    if size == 0:
        return '""'
    if size > SHOWN:
        return None
    limit = value.GetTarget().GetMaximumLengthOfSummary() \
        if hasattr(value.GetTarget(), "GetMaximumLengthOfSummary") else 1024
    error = lldb.SBError()
    data = value.GetProcess().ReadMemory(address, min(size, limit), error)
    if error.Fail():
        return None
    shown = data.decode("utf-8", "backslashreplace")
    for char, escaped in (("\\", "\\\\"), ('"', '\\"'), ("\n", "\\n"),
                          ("\r", "\\r"), ("\t", "\\t"), ("\0", "\\0")):
        shown = shown.replace(char, escaped)
    return '"' + shown + '"' + ("..." if size > limit else "")


def string_summary(value, _):
    value = value.GetNonSyntheticValue()
    rep = member(value, "rep_")
    # The last byte: 23 - size for a string in the object, and with the top
    # bit set for one on the heap (lib/std/string.kn).
    error = lldb.SBError()
    last = rep.GetData().GetUnsignedInt8(error, 23)
    if error.Fail():
        return None
    if last & 0x80:
        return text(value, number(rep, "heap", "data"), number(rep, "heap", "size"))
    return text(value, rep.GetLoadAddress(), 23 - last) if last <= 23 else None


def string_view_summary(value, _):
    value = value.GetNonSyntheticValue()
    return text(value, number(value, "data_"), number(value, "size_"))


def size_summary(value, _):
    return "size=%d" % value.GetNumChildren()


class Elements:
    """Children [0], [1]... of a container: count() and at(i) say which."""

    def __init__(self, value, _):
        self.value = value
        self.size = 0

    def update(self):
        try:
            self.size = self.count()
        except Exception:
            self.size = 0
        if self.size > SHOWN:
            self.size = 0
        return False

    def num_children(self):
        return self.size

    def has_children(self):
        return True

    def get_child_index(self, name):
        try:
            return int(name.strip("[]"))
        except ValueError:
            return -1

    def get_child_at_index(self, index):
        if not 0 <= index < self.size:
            return None
        address, kind = self.at(index)
        return element_at(self.value, "[%d]" % index, address, kind)


class Contiguous(Elements):
    """vector, span and initializer_list: a pointer and a size."""

    pointer = "data_"

    def count(self):
        first = member(self.value, self.pointer)
        self.kind = first.GetType().GetPointeeType()
        self.first = first.GetValueAsUnsigned(0)
        return number(self.value, "size_")

    def at(self, index):
        return self.first + index * self.kind.GetByteSize(), self.kind


class InitializerList(Contiguous):
    pointer = "first_"


class Array(Elements):
    def count(self):
        elements = member(self.value, "elems_")
        self.kind = elements.GetType().GetArrayElementType()
        self.first = elements.GetLoadAddress()
        size = self.kind.GetByteSize()
        return elements.GetByteSize() // size if size else 0

    def at(self, index):
        return self.first + index * self.kind.GetByteSize(), self.kind


class Deque(Elements):
    """Blocks of as many elements as fit in 4096 bytes, a power of two."""

    def count(self):
        blocks = member(self.value, "map_")
        self.kind = blocks.GetType().GetPointeeType().GetPointeeType()
        self.map = blocks.GetValueAsUnsigned(0)
        self.start = number(self.value, "start_")
        self.shift = 0
        while self.kind.GetByteSize() << (self.shift + 1) <= 4096:
            self.shift += 1
        return number(self.value, "size_")

    def at(self, index):
        place = self.start + index
        error = lldb.SBError()
        block = self.value.GetProcess().ReadPointerFromMemory(
            self.map + 8 * (place >> self.shift), error)
        within = place & ((1 << self.shift) - 1)
        return block + within * self.kind.GetByteSize(), self.kind


class HashTable(Elements):
    """unordered_map and unordered_set: the entries whose control byte has
    its top bit clear are there."""

    def count(self):
        table = member(self.value, "table_")
        entries = member(table, "entries_")
        self.kind = entries.GetType().GetPointeeType()
        self.first = entries.GetValueAsUnsigned(0)
        capacity = number(table, "capacity_")
        self.places = []
        if number(table, "size_") == 0 or capacity > SHOWN:
            return 0
        error = lldb.SBError()
        state = self.value.GetProcess().ReadMemory(
            number(table, "state_"), capacity, error)
        if error.Success():
            self.places = [i for i, mark in enumerate(state) if mark < 0x80]
        return len(self.places)

    def at(self, index):
        return self.first + self.places[index] * self.kind.GetByteSize(), self.kind


class Holder:
    """One value or none: which() says which member it is, and its name."""

    def __init__(self, value, _):
        self.value = value
        self.child = None

    def update(self):
        try:
            self.child = self.which()
        except Exception:
            self.child = None
        return False

    def num_children(self):
        return 1 if self.child and self.child.IsValid() else 0

    def has_children(self):
        return True

    def get_child_index(self, name):
        return 0 if self.child and name == self.child.GetName() else -1

    def get_child_at_index(self, index):
        return self.child if index == 0 else None


class Optional(Holder):
    def which(self):
        if number(self.value, "has_"):
            return member(self.value, "data_").GetChildAtIndex(0).Clone("value")
        return None


class Expected(Holder):
    def which(self):
        data = member(self.value, "data_")
        if not data.IsValid():  # expected<void, E>
            data = member(self.value, "all_", "data_")
            if number(self.value, "all_", "has_"):
                return None
            return member(data, "error")
        return member(data, "value" if number(self.value, "has_") else "error")


class Variant(Holder):
    def which(self):
        data = member(self.value, "data_")
        index = number(self.value, "index_")
        return data.GetChildAtIndex(index).Clone("[%d]" % index)


class UniquePtr(Holder):
    def which(self):
        pointer = member(self.value, "ptr_")
        return pointer.Dereference().Clone("*") if pointer.GetValueAsUnsigned(0) else None


def optional_summary(value, _):
    return "a value" if number(value.GetNonSyntheticValue(), "has_") else "nullopt"


def expected_summary(value, _):
    raw = value.GetNonSyntheticValue()
    has = member(raw, "has_")
    if not has.IsValid():
        has = member(raw, "all_", "has_")
    return "a value" if has.GetValueAsUnsigned(0) else "an error"


def variant_summary(value, _):
    raw = value.GetNonSyntheticValue()
    return "alternative %d" % number(raw, "index_")


def unique_ptr_summary(value, _):
    address = number(value.GetNonSyntheticValue(), "ptr_")
    return "0x%016x" % address if address else "nullptr"


def __lldb_init_module(debugger, _):
    def summary(kind, function, more="-e"):
        """more: "-e" to show the children too."""
        debugger.HandleCommand(
            'type summary add -w %s %s -x "^std::kern::%s$" -F %s.%s'
            % (CATEGORY, more, kind, __name__, function.__name__))

    def children(kind, provider):
        debugger.HandleCommand(
            'type synthetic add -w %s -x "^std::kern::%s$" -l %s.%s'
            % (CATEGORY, kind, __name__, provider.__name__))

    summary("string", string_summary, "")
    summary("string_view", string_view_summary, "")
    for kind, provider in (("vector<.+>", Contiguous), ("span<.+>", Contiguous),
                           ("initializer_list<.+>", InitializerList),
                           ("array<.+>", Array), ("deque<.+>", Deque),
                           ("unordered_map<.+>", HashTable),
                           ("unordered_set<.+>", HashTable)):
        summary(kind, size_summary)
        children(kind, provider)
    for kind, provider, function in (
            ("optional<.+>", Optional, optional_summary),
            ("expected<.+>", Expected, expected_summary),
            ("variant<.+>", Variant, variant_summary),
            ("unique_ptr<.+>", UniquePtr, unique_ptr_summary)):
        summary(kind, function)
        children(kind, provider)
    debugger.HandleCommand("type category enable " + CATEGORY)
