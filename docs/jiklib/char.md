# char

Conversions and character operations on single-byte values.

Classification and case mapping use the host C library. For Unicode code
points in UTF-8 text, use [jik/utf8](utf8.md).

## Types

_None._

## Functions

### `to_int(ch: char) -> int`

Return the unsigned byte value of `ch`, from 0 through 255. For example,
`char::to_int('A')` returns 65 and `char::to_int('\xff')` returns 255.

---

### `throws from_int(value: int) -> char`

Convert a byte value to a character. All values from 0 through 255 round-trip
through `to_int`, including zero (`'\0'`).

**Throws**
- If `value` is negative or greater than 255.

---

### `isalnum(ch: char) -> bool`

Wrapper around isalnum.

**Parameters**
1. `ch: char` - Character.

**Returns**
- true if character is an alphabet letter or digit, false otherwise.

---

### `isalpha(ch: char) -> bool`

Wrapper around isalpha.

**Parameters**
1. `ch: char` - Character.

**Returns**
- true if character is an alphabet letter, false otherwise.

---

### `isdigit(ch: char) -> bool`

Wrapper around isdigit.

**Parameters**
1. `ch: char` - Character.

**Returns**
- true if character is a digit, false otherwise.

---

### `islower(ch: char) -> bool`

Wrapper around islower.

**Parameters**
1. `ch: char` - Character.

**Returns**
- true if character is a lowercase alphabet letter, false otherwise.

---

### `isspace(ch: char) -> bool`

Wrapper around isspace.

**Parameters**
1. `ch: char` - Character.

**Returns**
- true if character is a whitespace character, false otherwise.

---

### `isupper(ch: char) -> bool`

Wrapper around isupper.

**Parameters**
1. `ch: char` - Character.

**Returns**
- true if character is an uppercase alphabet letter, false otherwise.

---

### `isxdigit(ch: char) -> bool`

Wrapper around isxdigit.

**Parameters**
1. `ch: char` - Character.

**Returns**
- true if character is a hexadecimal digit, false otherwise.

---

### `tolower(ch: char) -> char`

Wrapper around tolower.

**Parameters**
1. `ch: char` - Character.

**Returns**
- Lowercase variant if possible, otherwise returns input.

---

### `toupper(ch: char) -> char`

Wrapper around toupper.

**Parameters**
1. `ch: char` - Character.

**Returns**
- Uppercase variant if possible, otherwise returns input.
