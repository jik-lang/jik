# bytes

Binary-safe byte sequences and growable byte buffers.

`Bytes` stores immutable raw byte data. `ByteBuf` is a mutable growable byte
buffer for constructing binary data. Neither type is NUL-terminated by
contract, and both can contain byte value `0`.

Notes:
- `String` is text. Use `from_string` or `buf_append_string` to copy text bytes
  into binary storage.
- Use `to_hex` for binary display.
- Use `to_string` to copy nonzero bytes, or `to_string_ascii` to require ASCII.
  Use [jik/utf8](utf8.md) to check that the bytes form valid UTF-8.
- All allocations are performed in the provided `Region`.
- `Bytes` and `ByteBuf` have default initializers. `bytes::Bytes{}`,
  `bytes::ByteBuf{}`, and typed declarations such as `b: bytes::Bytes` create
  empty values in the local region.

Read-only inputs marked `foreign` can come from any region. Appending data
copies it into the destination buffer. Conversions allocate independent
results in the requested region.

## Types

### `ByteBuf`

Mutable growable byte buffer allocated in a `Region`.

### `Bytes`

Immutable byte sequence allocated in a `Region`.

## Functions

### `buf_append(buf: ByteBuf, foreign bytes: Bytes) -> void`

Append all bytes from an immutable byte sequence.

**Parameters**
1. `buf: ByteBuf` - Byte buffer.
2. `foreign bytes: Bytes` - Bytes to append.

---

### `buf_append_string(buf: ByteBuf, foreign text: String) -> void`

Append a string's exact bytes.

**Parameters**
1. `buf: ByteBuf` - Byte buffer.
2. `foreign text: String` - String to append.

---

### `buf_clear(buf: ByteBuf) -> void`

Clear a byte buffer without reclaiming region memory.

**Parameters**
1. `buf: ByteBuf` - Byte buffer.

---

### `buf_from_string(foreign text: String, region: Region) -> ByteBuf`

Create a byte buffer initialized from a string's exact bytes.

**Parameters**
1. `foreign text: String` - Source string.
2. `region: Region` - Allocation region.

**Returns**
- New `ByteBuf`.

---

### `buf_get(buf: ByteBuf, index: int) -> char`

Get one byte from a byte buffer by index.

**Parameters**
1. `buf: ByteBuf` - Byte buffer.
2. `index: int` - Byte index.

**Returns**
- Byte at `index`.

---

### `buf_len(buf: ByteBuf) -> int`

Get the length of a byte buffer.

**Parameters**
1. `buf: ByteBuf` - Byte buffer.

**Returns**
- Number of bytes currently stored, capped at 2,147,483,647.

---

### `buf_new(region: Region) -> ByteBuf`

Create an empty mutable byte buffer. This is also the default initializer used
by `bytes::ByteBuf{}` and typed declarations without an initializer.

**Parameters**
1. `region: Region` - Allocation region.

**Returns**
- Empty `ByteBuf`.

---

### `buf_push(buf: ByteBuf, byte: char) -> void`

Append one byte.

**Parameters**
1. `buf: ByteBuf` - Byte buffer.
2. `byte: char` - Byte to append.

---

### `throws buf_push_int(buf: ByteBuf, byte: int) -> void`

Append one integer value after validating it is a byte.

**Parameters**
1. `buf: ByteBuf` - Byte buffer.
2. `byte: int` - Integer byte value.

**Throws**
- If `byte` is outside `0..255`.

---

### `equals(foreign left: Bytes, foreign right: Bytes) -> bool`

Return whether two byte sequences have identical contents.

**Parameters**
1. `foreign left: Bytes` - Left byte sequence.
2. `foreign right: Bytes` - Right byte sequence.

**Returns**
- `true` if lengths and contents are equal.

---

### `from_string(foreign text: String, region: Region) -> Bytes`

Copy a string's exact bytes into a byte sequence.

**Parameters**
1. `foreign text: String` - Source string.
2. `region: Region` - Allocation region.

**Returns**
- Copied `Bytes`.

---

### `get(bytes: Bytes, index: int) -> char`

Get one byte by index.

**Parameters**
1. `bytes: Bytes` - Byte sequence.
2. `index: int` - Byte index.

**Returns**
- Byte at `index`.

---

### `len(bytes: Bytes) -> int`

Get the length of a byte sequence.

**Parameters**
1. `bytes: Bytes` - Byte sequence.

**Returns**
- Number of bytes, capped at 2,147,483,647. Use `len_fits_int` to check for larger inputs.

---

### `len_fits_int(bytes: Bytes) -> bool`

Return whether the full byte count fits in a Jik `int`. Use this when
you need to distinguish exactly 2,147,483,647 bytes from a larger input.

---

### `new(region: Region) -> Bytes`

Create an empty byte sequence. This is also the default initializer used by
`bytes::Bytes{}` and typed declarations without an initializer.

**Parameters**
1. `region: Region` - Allocation region.

**Returns**
- Empty `Bytes`.

---

### `slice(foreign bytes: Bytes, start: int, stop: int, region: Region) -> Bytes`

Copy a byte range.

**Parameters**
1. `foreign bytes: Bytes` - Source byte sequence, which may belong to another region.
2. `start: int` - Start byte index, inclusive.
3. `stop: int` - Stop byte index, exclusive.
4. `region: Region` - Allocation region.

**Returns**
- Copied byte range.

---

### `to_bytes(foreign buf: ByteBuf, region: Region) -> Bytes`

Copy a byte buffer into an immutable byte sequence.

**Parameters**
1. `foreign buf: ByteBuf` - Byte buffer.
2. `region: Region` - Allocation region.

**Returns**
- Copied `Bytes`.

---

### `to_hex(foreign bytes: Bytes, region: Region) -> String`

Convert bytes to lowercase hexadecimal text.

**Parameters**
1. `foreign bytes: Bytes` - Byte sequence.
2. `region: Region` - Allocation region.

**Returns**
- Hexadecimal representation.

---

### `throws to_string(foreign bytes: Bytes, region: Region) -> String`

Copy the exact bytes into a string without checking their encoding.
This preserves non-ASCII bytes, including incomplete UTF-8 sequences.
The operation fails at the first zero byte because Jik strings cannot
contain one. The error reports its byte offset.

---

### `throws to_string_ascii(foreign bytes: Bytes, region: Region) -> String`

Convert known ASCII text bytes to a `String`.

**Parameters**
1. `foreign bytes: Bytes` - Byte sequence.
2. `region: Region` - Allocation region.

**Returns**
- Copied ASCII text.

**Throws**
- If any byte is `0` or greater than `127`.
