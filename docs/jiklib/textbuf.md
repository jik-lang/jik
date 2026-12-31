# textbuf

Growable buffer for validated UTF-8 text.

Use `append_string` for Jik strings, `push` for individual code points and
`append` for [`utf8::Text`](utf8.md) values. Each operation copies its input
into the buffer's region. If an operation fails, the contents and both
counts stay unchanged.

## Types

### `TextBuf`

Mutable UTF-8 text allocated in a `Region`. Both `textbuf::new()` and
`textbuf::TextBuf{}` create an empty buffer. The buffer can hold up to
2,147,483,647 bytes, including zero bytes (U+0000).

Treat the fields `_data` and `_count` as internal. Changing them can
invalidate the text or its code point count.

Use [`bytes::ByteBuf`](bytes.md) for arbitrary bytes or input chunks
that can split a UTF-8 sequence.

**Example**

```jik
use "jik/textbuf"

func main():
    buf := textbuf::new()
    must buf.append_string("beach ")
    must buf.push(127796)    // 🌴
    println(buf.len())       // 7 code points
    println(buf.size())      // 10 bytes

    destination := buf.to_text()
    buf.clear()
    must buf.append_string("Off to the ")
    must buf.append(destination)
    message := buf.to_text()
    println(must message.to_string())    // Off to the beach 🌴
end
```

## Functions

### `throws append(buf: TextBuf, foreign text: utf8::Text) -> void`

Append validated text, including any NUL characters.

**Parameters**
1. `buf: TextBuf` - Destination buffer.
2. `foreign text: utf8::Text` - Text to append.

**Throws**
- If the result would exceed the size limit.

**Notes**
- The buffer uses the existing code point count and skips validation.

---

### `throws append_string(buf: TextBuf, foreign s: String) -> void`

Validate and append a complete UTF-8 string.

**Parameters**
1. `buf: TextBuf` - Destination buffer.
2. `foreign s: String` - String to validate and append.

**Throws**
- If `s` is malformed. The error reports the byte offset of the first invalid sequence within `s`.
- If the result would exceed the size limit.

---

### `clear(buf: TextBuf) -> void`

Empty the buffer and reset both counts to zero.

**Parameters**
1. `buf: TextBuf` - Buffer to clear.

**Notes**
- The buffer retains its capacity for reuse. Clearing it does not reclaim region storage.

---

### `from_text(foreign text: utf8::Text, r: Region) -> TextBuf`

Create a buffer from existing text.

**Parameters**
1. `foreign text: utf8::Text` - Initial content.
2. `r: Region` - Allocation region for the buffer.

**Returns**
- A new `TextBuf` containing an independent copy of `text`.

---

### `len(buf: TextBuf) -> int`

Count the code points in the buffer.

**Parameters**
1. `buf: TextBuf` - Source buffer.

**Returns**
- The number of Unicode code points.

**Notes**
- The buffer stores this count, so lookup takes constant time.
- A letter and a combining accent count as two code points.

---

### `new(r: Region) -> TextBuf`

Create an empty text buffer.

**Parameters**
1. `r: Region` - Allocation region for the buffer. Omit it for a local buffer.

**Returns**
- An empty `TextBuf`.

---

### `throws push(buf: TextBuf, value: int) -> void`

Encode and append one Unicode scalar value as one to four UTF-8 bytes.

**Parameters**
1. `buf: TextBuf` - Destination buffer.
2. `value: int` - Numeric code point. A value of `0` appends U+0000 (NUL).

**Throws**
- If `value` is negative, exceeds 1,114,111, or falls in the surrogate range from 55,296 through 57,343.
- If the result would exceed the size limit.

---

### `size(buf: TextBuf) -> int`

Measure the size of the UTF-8 encoding.

**Parameters**
1. `buf: TextBuf` - Source buffer.

**Returns**
- The number of bytes in the buffer.

**Notes**
- The buffer stores this count, so lookup takes constant time.

---

### `to_text(foreign buf: TextBuf, r: Region) -> utf8::Text`

Copy the buffer contents into immutable text without revalidating the bytes.

**Parameters**
1. `foreign buf: TextBuf` - Source buffer.
2. `r: Region` - Allocation region for the result.

**Returns**
- A new `utf8::Text` containing all code points in the buffer.

**Notes**
- The buffer stays unchanged. You can clear or reuse it without affecting the returned text.
- If the text contains NUL, `text.to_string()` throws. Use `text.to_bytes()` to preserve all bytes.
