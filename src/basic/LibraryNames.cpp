#include "basic/LibraryNames.h"

#include "llvm/ADT/StringSwitch.h"

/// Functions and the classes that go with them.
static llvm::StringRef insteadOfFunction(llvm::StringRef Name) {
  return llvm::StringSwitch<llvm::StringRef>(Name)
      .Case("terminate",
            "; Kern has no exceptions, 'std::abort' stops the program")
      .Case("make_optional",
            "; write 'std::optional{value}', or 'std::optional<T>"
            "{std::in_place, ...}' to make the T right there")
      .Cases({"bind", "bind_front", "bind_back", "not_fn", "mem_fn"},
             "; write a lambda")
      .Case("invoke", "; call it, 'f(...)': there are no pointers to members")
      .Cases({"ref", "cref", "reference_wrapper"},
             "; take a pointer, or capture it in a lambda by reference")
      .Case("addressof", "; write '&', which no class can change")
      .Cases({"shared_ptr", "weak_ptr", "make_shared", "allocate_shared",
              "enable_shared_from_this"},
             "; an object has one owner, a 'std::unique_ptr', and the others "
             "have pointers to it")
      .Case("make_unique_for_overwrite",
            "; write 'std::make_unique', every object starts with a value")
      .Case("move_only_function",
            "; take the function as a template parameter: a "
            "'std::function' has to be able to copy it")
      .Cases(
          {"stoi", "stol", "stoll", "stoul", "stoull", "stof", "stod"},
          "; 'std::from_chars' reads a number and says whether there was one")
      .Cases({"cout", "cerr", "clog"}, "; write 'std::print' or 'std::println'")
      .Case("to_array", "; write 'std::array a = {...}', which works out the "
                        "type and the size")
      .Case("unreachable", "; 'std::panic' says that the program got to where "
                           "it should not")
      .Cases({"cmp_equal", "cmp_not_equal", "cmp_less", "cmp_greater",
              "cmp_less_equal", "cmp_greater_equal"},
             "; numbers of different types do not compare, so convert one, "
             "after 'std::in_range' if it may not fit")
      .Cases({"begin", "end", "rbegin", "rend", "size", "empty", "data"},
             "; it is a member function: 'v.size()'")
      .Cases({"cbegin", "cend", "crbegin", "crend"},
             "; write 'std::as_const(v).begin()'")
      .Case("ssize", "; write 'ptrdiff_t(v.size())'")
      .Cases({"next", "prev", "advance"},
             "; write 'it + n' or 'it - n', or '++' for an iterator that "
             "only goes step by step")
      .Case("distance", "; subtract them, 'last - first'")
      .Case("iter_swap", "; write 'std::swap(*a, *b)'")
      .Case("make_reverse_iterator", "; write 'std::reverse_iterator{it}'")
      .Cases({"accumulate", "reduce"},
             "; write 'std::fold_left(v, init, f)', where f adds two up")
      .Cases({"transform_reduce", "inner_product"},
             "; write 'std::fold_left(v, init, f)', where f does both")
      .Case("partial_sum", "; write 'std::inclusive_scan'")
      .Cases({"transform_inclusive_scan", "transform_exclusive_scan"},
             "; scan 'v | std::views::transform(f)'")
      .Cases({"copy_n", "fill_n", "generate_n", "for_each_n"},
             "; the algorithms take a range, and 'std::views::take(v, n)' is "
             "the one of the first n elements")
      .Case("copy_backward",
            "; 'std::shift_right' moves elements towards the end, and "
            "'v.insert_range' makes room in the middle of a container")
      .Cases({"remove_copy", "remove_copy_if"},
             "; write 'std::copy_if' with the opposite condition")
      .Cases({"replace_copy", "replace_copy_if"}, "; write 'std::transform'")
      .Case("reverse_copy", "; copy 'v | std::views::reverse'")
      .Case("rotate_copy", "; copy 'std::views::drop(v, n)', then "
                           "'std::views::take(v, n)'")
      .Case("random_shuffle", "; write 'std::shuffle(v, g)', where g is a "
                              "'std::mt19937_64'")
      .Cases({"default_random_engine", "minstd_rand", "minstd_rand0",
              "ranlux24", "ranlux48", "knuth_b", "philox4x32", "philox4x64"},
             "; write 'std::mt19937_64'")
      .Cases({"fabs", "fabsf", "absf"}, "; write 'std::abs'")
      .Cases({"sqrtf", "sqrtl", "floorf", "ceilf", "truncf", "roundf", "fmodf",
              "powf", "expf", "logf", "sinf", "cosf", "tanf", "atan2f",
              "hypotf"},
             "; the name without the letter at the end takes a float and "
             "gives a float")
      .Cases({"fmin", "fmax"}, "; write 'std::min' or 'std::max'")
      .Cases({"lround", "llround", "lrint", "llrint"},
             "; write 'int64_t(std::round(x))'")
      .Cases({"rand", "srand"},
             "; write 'std::uniform_int_distribution{a, b}(g)', where g is a "
             "'std::mt19937_64'")
      .Case("jthread", "; a 'std::thread' waits for the thread at its end")
      .Case("async", "; run it in a 'std::thread' that writes the result to "
                     "a variable")
      .Cases({"call_once", "once_flag"},
             "; a 'static' variable in a function is initialized once, by "
             "the first thread that gets there")
      .Case("scoped_lock", "; write a 'std::lock_guard' for each mutex, in "
                           "the same order everywhere")
      .Cases({"recursive_mutex", "timed_mutex", "recursive_timed_mutex",
              "shared_mutex", "shared_lock"},
             "; there is one kind, 'std::mutex'")
      .Cases({"atomic_flag", "atomic_bool"}, "; write 'std::atomic<bool>'")
      .Case("atomic_int", "; write 'std::atomic<int32_t>'")
      .Cases({"memory_order", "memory_order_consume"},
             "; the orders are 'std::memory_order_relaxed', "
             "'memory_order_acquire', 'memory_order_release', "
             "'memory_order_acq_rel' and 'memory_order_seq_cst'")
      .Cases({"make_move_iterator", "move_iterator", "move_backward"},
             "; 'v | std::views::as_rvalue' gives the elements up to be moved")
      .Cases({"plus", "minus", "multiplies", "divides", "modulus", "negate",
              "logical_and", "logical_or", "logical_not", "not_equal_to",
              "less_equal", "greater_equal"},
             "; write a lambda")
      .Default("");
}

std::string kern::insteadOfStdName(llvm::StringRef Name) {
  if (llvm::StringRef Found = insteadOfFunction(Name); !Found.empty())
    return Found.str();
  if (Name == "enable_if" || Name == "enable_if_t" || Name == "void_t")
    return "; a template says what it needs with 'requires'";
  if (Name == "integral_constant" || Name == "bool_constant" ||
      Name == "true_type" || Name == "false_type")
    return "; write a 'constexpr' variable, or a variable template";
  if (Name == "weak_ordering")
    return "; '<=>' gives a 'std::strong_ordering', or for floating-point "
           "numbers a 'std::partial_ordering'";
  if (Name == "stringstream" || Name == "ostringstream")
    return "; 'std::format' makes a string, and 'std::format_to' with "
           "'std::back_inserter' appends to one";
  if (Name == "basic_string" || Name == "basic_string_view" ||
      Name == "wstring" || Name == "u8string" || Name == "u16string" ||
      Name == "u32string" || Name == "wstring_view" ||
      Name == "u8string_view" || Name == "u16string_view" ||
      Name == "u32string_view")
    return "; there is one kind of text, UTF-8 in a 'std::string' or a "
           "'std::string_view'";
  if (Name == "format_error")
    return "; a formatter says what is wrong with 'ctx.error(...)'";
  if (Name == "stack")
    return "; a 'std::vector' is one: 'push_back', 'back' and 'pop_back'";
  if (Name == "list" || Name == "forward_list")
    return "; write a 'std::vector': going through a list follows a pointer "
           "for every element";
  if (Name == "unordered_multimap")
    return "; write 'std::unordered_map<K, std::vector<V>>', or "
           "'std::flat_multimap'";
  if (Name == "unordered_multiset")
    return "; write 'std::unordered_map<K, size_t>' to count, or "
           "'std::flat_multiset'";
  if (Name == "byte")
    return "; write 'uint8_t'";
  if (Name == "remove_cv" || Name == "remove_cv_t")
    return "; write 'std::remove_const_t'";
  if (Name == "decay" || Name == "decay_t")
    return "; write 'std::remove_cvref_t'";
  if (!Name.consume_front("is_"))
    return "";
  bool IsValue = Name.consume_back("_v");
  llvm::StringRef Concept =
      llvm::StringSwitch<llvm::StringRef>(Name)
          .Cases({"integral", "floating_point", "constructible",
                  "copy_constructible", "move_constructible", "destructible",
                  "swappable", "invocable"},
                 Name == "constructible" ? "constructible_from" : Name)
          .Case("signed", "signed_integral")
          .Case("unsigned", "unsigned_integral")
          .Case("convertible", "convertible_to")
          .Case("default_constructible", "default_initializable")
          .Case("assignable", "assignable_from")
          .Case("copy_assignable", "assignable_from<T&, const T&>")
          .Case("move_assignable", "assignable_from<T&, T>")
          .Default("");
  if (!Concept.empty())
    return "; it is the concept 'std::" + Concept.str() + "'";
  if (Name.starts_with("nothrow_"))
    return "; no function can throw";
  return IsValue ? "" : "; write 'std::is_" + Name.str() + "_v'";
}

std::string kern::insteadOfStdMember(llvm::StringRef Class,
                                     llvm::StringRef Name) {
  bool IsText = Class == "string" || Class == "string_view";
  if (Name == "at" && (IsText || Class == "vector" || Class == "array" ||
                       Class == "span" || Class == "deque"))
    return "; '[]' checks the index";
  if (Name == "cbegin" || Name == "cend" || Name == "crbegin" ||
      Name == "crend")
    return "; write 'std::as_const(x)." + Name.drop_front().str() + "()'";
  bool IsHashed = Class == "unordered_map" || Class == "unordered_set";
  if (IsHashed && (Name == "merge" || Name == "extract"))
    return "; there are no nodes to hand over: 'insert_range' puts in the "
           "entries of another container";
  if (IsHashed && (Name.contains("bucket") || Name.contains("load_factor") ||
                   Name == "rehash"))
    return "; the table has no buckets, and 'reserve' makes room for so many "
           "entries";
  if (IsText && Name == "npos")
    return "; a search gives a 'std::optional', which is empty when nothing "
           "is found";
  if (IsText && Name == "compare")
    return "; write '<=>', '<' or '=='";
  return "";
}

std::string kern::insteadOfViewName(llvm::StringRef Name) {
  return llvm::StringSwitch<const char *>(Name)
      .Case("lazy_split", "; write 'split'")
      .Case("common", "; it is not needed: a range can end in a place of "
                      "another type everywhere")
      .Case("counted", "; write 'std::span<T>{p, n}'")
      .Cases({"adjacent_transform", "pairwise_transform"},
             "; write 'adjacent<N> | transform', the function taking a tuple")
      .Case("to", "; write 'std::to<std::vector<T>>()'")
      .Default("");
}

std::string kern::notImported(llvm::StringRef Path) {
  if (Path == "std::views" || Path == "std::ranges::views")
    return "the views are in a module of their own; add 'import std.views;' "
           "at the top of the file and write 'std::views::filter'";
  if (Path == "std::simd")
    return "the SIMD types are in a module of their own; add "
           "'import std.simd;' at the top of the file";
  if (Path == "std::ranges")
    return "there is no 'std::ranges': the algorithms that take a whole "
           "container are in 'std' itself, 'std::sort(v)'";
  if (Path.starts_with("std::"))
    return "there is no '" + Path.str() + "' in the library";
  std::string Dotted;
  for (llvm::StringRef Rest = Path; !Rest.empty();) {
    auto [Part, Tail] = Rest.split("::");
    Dotted += (Dotted.empty() ? "" : ".") + Part.str();
    Rest = Tail;
  }
  return "'" + Path.str() +
         "' is not a module this file imports; add 'import " + Dotted +
         ";' at the top of the file";
}
