# utf8

UTF-8 validation, conversion, and text operations.

A **code point** is a number that represents a letter, a symbol, a combining
accent, or another part of text. UTF-8 encodes each code point in one to four
bytes. For example, `"A😀B"` contains three code points and occupies six bytes.

| Character | Code point index | Byte offset | Width in bytes |
|---|---:|---:|---:|
| A | 0 | 0 | 1 |
| 😀 | 1 | 1 | 4 |
| B | 2 | 5 | 1 |

`at` and `slice` take code point indices. `codepoint` and `width` take byte
offsets. Both start at zero.

## Types

### `Text`

Validated UTF-8 text allocated in a `Region`. `Text{}` creates empty text.
A zero byte represents the Unicode character U+0000 (NUL).

Treat `Text` as immutable. The fields `_data` and `_count` are internal by
convention. Changing them can invalidate the text or its code point count.

**Example**

```jik
use "jik/utf8"

func main():
    text := must utf8::from_string("A😀B")
    middle := must text.at(1)
    println(must middle.to_string())    // 😀

    part := must text.slice(1, 3)
    println(must part.to_string())      // 😀B

    for ch in text.chars():
        println(must ch.to_string())
    end
end
```

## Functions

### `throws at(foreign text: Text, index: int, r: Region) -> Text`

Extract one code point by index.

**Parameters**
1. `foreign text: Text` - Source text.
2. `index: int` - Zero-based code point index.
3. `r: Region` - Allocation region for the result.

**Returns**
- A new `Text` containing the selected code point.

**Throws**
- If `index` is negative or greater than or equal to `text.len()`.

**Notes**
- Each call scans from the beginning. For iteration, consider `chars` or `width`.

---

### `chars(foreign text: Text, r: Region) -> Vec[Text]`

Split the text into individual code points.

**Parameters**
1. `foreign text: Text` - Source text.
2. `r: Region` - Allocation region for the result.

**Returns**
- A vector containing a separate `Text` for each code point, in order.

**Notes**
- For large inputs, walking by byte offset with `width` avoids allocating a vector and its entries.

---

### `throws codepoint(text: Text, offset: int) -> int`

Decode one code point at a byte offset.

**Parameters**
1. `text: Text` - Source text.
2. `offset: int` - Zero-based byte offset of the first byte of a code point.

**Returns**
- The numeric value of the code point. For example, the emoji in `"A😀B"` starts at byte offset 1 and has the value 128512.

**Throws**
- If `offset` is negative, at or beyond `text.size()`, or in the middle of a code point.

---

### `codepoints(foreign text: Text, r: Region) -> Vec[int]`

Collect the numeric code points in the text.

**Parameters**
1. `foreign text: Text` - Source text.
2. `r: Region` - Allocation region for the result.

**Returns**
- A vector of integers in text order. For `"A😀B"`, the result is `[65, 128512, 66]`.

---

### `throws concat(foreign left: Text, foreign right: Text, r: Region) -> Text`

Join two texts. For repeated appends, use [`jik/textbuf`](textbuf.md)
to avoid copying the entire accumulated text at each step.

**Parameters**
1. `foreign left: Text` - First text.
2. `foreign right: Text` - Second text.
3. `r: Region` - Allocation region for the result.

**Returns**
- A new `Text` containing `left` followed by `right`, including any NUL characters.

**Throws**
- If the combined size exceeds 2,147,483,647 bytes.

**Example**

```jik
hello := must utf8::from_string("Hello ")
world := must utf8::from_string("世界")
message := must utf8::concat(hello, world)
println(must message.to_string())    // Hello 世界
```

---

### `encoded(text: Text) -> bytes::Bytes`

Access the immutable UTF-8 bytes without copying them.

**Parameters**
1. `text: Text` - Source text.

**Returns**
- The existing `bytes::Bytes` in the text's region, including any zero bytes.

**Notes**
- This operation takes constant time. Use `to_bytes` for an independent copy in a different region.

**Example**

```jik
text := must utf8::from_string("🌴")
println(bytes::to_hex(text.encoded()))    // f09f8cb4
```

---

### `equals(foreign left: Text, foreign right: Text) -> bool`

Compare two texts byte for byte. The inputs can belong to different regions.

**Parameters**
1. `foreign left: Text` - First text.
2. `foreign right: Text` - Second text.

**Returns**
- `true` if both texts contain exactly the same bytes, otherwise `false`.

**Notes**
- Two texts can look alike and compare unequal. For example, a single `é` differs from an `e` followed by a combining acute accent.

---

### `throws from_bytes(foreign data: bytes::Bytes, r: Region) -> Text`

Validate and copy a byte sequence.

**Parameters**
1. `foreign data: bytes::Bytes` - Source byte sequence.
2. `r: Region` - Allocation region for the result.

**Returns**
- A new `Text` preserving all input bytes, including zero bytes.

**Throws**
- If the input contains invalid UTF-8. The error reports the byte offset where the first invalid sequence starts.
- If the input exceeds 2,147,483,647 bytes.

---

### `throws from_codepoint(value: int, r: Region) -> Text`

Encode a single Unicode code point as UTF-8.

**Parameters**
1. `value: int` - Numeric Unicode code point.
2. `r: Region` - Allocation region for the result.

**Returns**
- A new `Text` containing one code point. For example, `must utf8::from_codepoint(128512)` produces `"😀"`.

**Throws**
- If `value` is negative, exceeds 1,114,111, or falls in the reserved surrogate range from 55,296 through 57,343.

---

### `throws from_string(foreign s: String, r: Region) -> Text`

Validate and copy the UTF-8 bytes of a Jik string.

**Parameters**
1. `foreign s: String` - Source string.
2. `r: Region` - Allocation region for the result.

**Returns**
- A new `Text` containing the validated string.

**Throws**
- If the input contains invalid UTF-8. The error reports the byte offset where the first invalid sequence starts.
- If the input exceeds 2,147,483,647 bytes.

---

### `len(text: Text) -> int`

Count the code points in the text.

**Parameters**
1. `text: Text` - Source text.

**Returns**
- The number of Unicode code points.

**Notes**
- One visible character can contain several code points. A letter followed by a combining accent counts as two.

---

### `size(text: Text) -> int`

Measure the length of the UTF-8 encoding.

**Parameters**
1. `text: Text` - Source text.

**Returns**
- The number of bytes in the text.

**Example**

```jik
text := must utf8::from_string("A😀B")
println(text.len())     // 3
println(text.size())    // 6
```

---

### `throws slice(foreign text: Text, start: int, stop: int, r: Region) -> Text`

Copy a range of code points.

**Parameters**
1. `foreign text: Text` - Source text.
2. `start: int` - First code point index to include, starting at zero.
3. `stop: int` - First code point index to exclude.
4. `r: Region` - Allocation region for the result.

**Returns**
- A new `Text` containing the selected range. Equal bounds produce empty text.

**Throws**
- If `start` is negative, `stop` is less than `start`, or `stop` exceeds `text.len()`.

**Notes**
- A slice always contains complete code points. It can still separate a combining accent from its letter.

---

### `to_bytes(foreign text: Text, r: Region) -> bytes::Bytes`

Copy the UTF-8 encoding into a byte sequence.

**Parameters**
1. `foreign text: Text` - Source text.
2. `r: Region` - Allocation region for the result.

**Returns**
- A new `bytes::Bytes` containing all bytes, including zero bytes.

**Notes**
- Use `encoded` to read the bytes directly in the text's region.
- `io::write_file_bytes` can write the result to a file.

---

### `throws to_string(foreign text: Text, r: Region) -> String`

Copy the text into a Jik string for printing or other string operations.

**Parameters**
1. `foreign text: Text` - Source text.
2. `r: Region` - Allocation region for the result.

**Returns**
- A new `String` containing the UTF-8 bytes.

**Throws**
- If the text contains NUL. The error reports the byte offset of the first NUL.

**Notes**
- Jik strings cannot contain zero bytes. To preserve them, call `to_bytes`.
- If characters look garbled in Windows Command Prompt, run `chcp 65001` before running your program.

---

### `throws width(text: Text, offset: int) -> int`

Get the width of one code point at a byte offset.

**Parameters**
1. `text: Text` - Source text.
2. `offset: int` - Zero-based byte offset of the first byte of a code point.

**Returns**
- The number of bytes occupied by the code point, from 1 to 4.

**Throws**
- If `offset` is negative, at or beyond `text.size()`, or in the middle of a code point.

**Notes**
- To walk the text, start at byte offset zero and advance by the width of each code point.

**Example**

```jik
text := must utf8::from_string("A😀B")
offset := 0
while offset < text.size():
    point := must text.codepoint(offset)
    println(point)
    offset += must text.width(offset)
end
```
