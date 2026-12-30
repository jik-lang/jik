# string

String utilities.

`String` stores UTF-8 bytes, but the operations in this module are byte-based.
Lengths, indices, and slices refer to byte offsets, not Unicode characters.

## Types

_None._

## Functions

### `from_int(value: int, region: Region) -> String`

Convert an integer to a string.

**Parameters**
1. `value: int` - Integer value.
2. `region: Region` - Allocation region for the result.

**Returns**
- A newly allocated decimal string.

---

### `from_double(value: double, region: Region) -> String`

Convert a double to a string.

**Parameters**
1. `value: double` - Double value.
2. `region: Region` - Allocation region for the result.

**Returns**
- A newly allocated string representation of the double.

---

### `from_bool(value: bool, region: Region) -> String`

Convert a boolean to a string.

**Parameters**
1. `value: bool` - Boolean value.
2. `region: Region` - Allocation region for the result.

**Returns**
- `"true"` or `"false"`.

---

### `from_char(value: char, region: Region) -> String`

Convert a nonzero character to a string.
Converting `'\0'` stops the program with a runtime error. Use
`bytes::ByteBuf` for data that can contain zero bytes.

**Parameters**
1. `value: char` - Character value.
2. `region: Region` - Allocation region for the result.

**Returns**
- A newly allocated one-byte string.

---

### `compare(foreign left: String, foreign right: String) -> int`

Compare two strings lexicographically by byte value.

**Parameters**
1. `left: String` - Left string.
2. `right: String` - Right string.

**Returns**
- A value less than zero if `left` precedes `right`, zero if they are equal, or a value greater than zero if `left` follows `right`.

---

### `contains(foreign s: String, foreign needle: String) -> bool`

Return whether `s` contains `needle` as a substring.

**Parameters**
1. `foreign s: String` - Source string.
2. `foreign needle: String` - Substring to search for.

**Returns**
- `true` if `needle` occurs in `s`, otherwise `false`.

**Notes**
- An empty `needle` is contained in every string, including an empty string.

---

### `ends_with(foreign s: String, foreign suffix: String) -> bool`

Return whether `s` ends with `suffix`.

**Parameters**
1. `foreign s: String` - Source string.
2. `foreign suffix: String` - Suffix to check.

**Returns**
- `true` if `s` ends with `suffix`, otherwise `false`.

---

### `find(foreign s: String, foreign needle: String) -> int`

Find the first occurrence of `needle` in `s`.

**Parameters**
1. `foreign s: String` - Source string.
2. `foreign needle: String` - Substring to search for.

**Returns**
- First match byte index or `-1`.

**Notes**
- Returns the start byte index of the first match, or `-1` if no match exists.

---

### `join(foreign parts: Vec[String], foreign delim: String, r: Region) -> String`

Join strings from `parts` with `delim` inserted between adjacent elements.

**Parameters**
1. `foreign parts: Vec[String]` - Input string parts.
2. `foreign delim: String` - Delimiter string.
3. `r: Region` - Allocation region for the joined string.

**Returns**
- A newly allocated joined string.

**Notes**
- If `parts` is empty, the function returns an empty string.

---

### `replace(foreign s: String, foreign needle: String, foreign repl: String, region: Region) -> String`

Replace all occurrences of `needle` in `s` with `repl`.

**Parameters**
1. `foreign s: String` - Source string.
2. `foreign needle: String` - Substring to replace.
3. `foreign repl: String` - Replacement substring.
4. `region: Region` - Allocation region for the result.

**Returns**
- A newly allocated string with all matches replaced.

**Notes**
- If `needle` is empty, the function returns a copy of `s`.

---

### `copy(foreign s: String, region: Region) -> String`

Copy a string into a different allocation region.

**Parameters**
1. `foreign s: String` - Source string.
2. `region: Region` - Allocation region for the result.

**Returns**
- A newly allocated string in the destination region.

---

### `throws slice(foreign s: String, from: int, to: int, region: Region) -> String`

Return a substring of `s` from byte index `start` (inclusive) to byte index `end` (exclusive).

**Behavior**
- Throws on failure.

**Parameters**
1. `foreign s: String` - Source string.
2. `from: int` - Start byte index (inclusive).
3. `to: int` - End byte index (exclusive).
4. `region: Region` - Allocation region for the result.

**Returns**
- A newly allocated substring.

For copying slices in the source string's region, use slice syntax instead:

```jik
middle := s[1:4]
prefix := s[:4]
suffix := s[1:]
copy := s[:]
```

These bounds are non-negative byte offsets and follow the same half-open range
convention. The explicit `string::slice` function remains appropriate when the
destination region must be selected.

---

### `split(foreign s: String, foreign delim: String, r: Region) -> Vec[String]`

Split a string by a delimiter.

**Parameters**
1. `foreign s: String` - Input string.
2. `foreign delim: String` - Delimiter string.
3. `r: Region` - Allocation region for the output vector.

**Returns**
- A vector of tokens.

---

### `starts_with(foreign s: String, foreign prefix: String) -> bool`

Return whether `s` starts with `prefix`.

**Parameters**
1. `foreign s: String` - Source string.
2. `foreign prefix: String` - Prefix to check.

**Returns**
- `true` if `s` starts with `prefix`, otherwise `false`.

---

### `throws to_double(s: String) -> double`

Convert a string to a double.

**Behavior**
- Throws on failure.

**Parameters**
1. `s: String` - Input string.

**Returns**
- Parsed double value.

---

### `throws to_int(s: String) -> int`

Convert a string to an integer.

**Behavior**
- Throws on failure.

**Parameters**
1. `s: String` - Input string.

**Returns**
- Parsed integer value.

---

### `trim(foreign s: String, region: Region) -> String`

Return a copy of `s` with leading and trailing whitespace removed.

**Parameters**
1. `foreign s: String` - Source string.
2. `region: Region` - Allocation region for the result.

**Returns**
- Trimmed string.

**Notes**
- Whitespace is classified using `char::isspace`.
- Whitespace classification is byte-based.
