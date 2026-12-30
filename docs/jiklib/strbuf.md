# strbuf

Growable string buffer.

`StrBuf` stores a NUL-terminated byte buffer in a region. Growth allocates a
new buffer in the same region and copies existing content.

Notes:
- This is a byte buffer; it does not enforce UTF-8 boundaries.
- All allocations are performed in the provided `Region`.

## Types

### `StrBuf`

Opaque string buffer allocated in a `Region`.

Default construction creates an empty buffer in the chosen region.

## Functions

### `append(buf: StrBuf, foreign text: String) -> void`

Append a string to the end of the buffer.

**Parameters**
1. `buf: StrBuf` - Buffer.
2. `foreign text: String` - String to append.

---

### `append_char(buf: StrBuf, ch: char) -> void`

Append a single nonzero byte to the end of the buffer.
Appending `'\0'` stops the program with a runtime error. Use
`bytes::ByteBuf` for data that can contain zero bytes.

**Parameters**
1. `buf: StrBuf` - Buffer.
2. `ch: char` - Byte to append.

---

### `clear(buf: StrBuf) -> void`

Clears the buffer.

**Parameters**
1. `buf: StrBuf` - Buffer.

**Notes**
- Does not deallocate or free anything, just resets the buffer pointer.

---

### `len(buf: StrBuf) -> int`

Get the length of the buffer in bytes.

**Parameters**
1. `buf: StrBuf` - Buffer.

**Returns**
- The number of bytes in the buffer.

---

### `new(foreign text: String, region: Region) -> StrBuf`

Create a new buffer from initial content.

**Parameters**
1. `foreign text: String` - Initial content.
2. `region: Region` - Allocation region.

**Returns**
- A new `StrBuf`.

---

### `new_empty(region: Region) -> StrBuf`

Create an empty buffer. Jik also uses this function for default construction of `StrBuf` fields.

**Parameters**
1. `region: Region` - Allocation region.

**Returns**
- An empty `StrBuf`.

---

### `pop(buf: StrBuf) -> char`

Pop a single byte from the end of the buffer.

**Parameters**
1. `buf: StrBuf` - Buffer.

**Returns**
- A byte from the end of the buffer.

---

### `print(buf: StrBuf) -> void`

Prints the buffer.

**Parameters**
1. `buf: StrBuf` - Buffer.

---

### `to_string(foreign buf: StrBuf, region: Region) -> String`

Converts the buffer contents to a String.

**Parameters**
1. `foreign buf: StrBuf` - Buffer.
2. `region: Region` - Region to allocate the String.

**Returns**
- Contents of the buffer as a String.
