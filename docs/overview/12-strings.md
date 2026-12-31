[Back to overview](../overview.md)

# 12. Strings

A `String` stores text as a sequence of bytes. Like other composite values, strings live in regions.

### 12.1 Creating strings

Use double quotes for a `String` and single quotes for a one-byte `char`.

```jik
name := "Alice"
initial := 'A'
empty: String       // defaults to ""
name = "Bob"        // assigns a new string
// name[0] = 'R'    // compile error
```

Strings are immutable. You can assign another string to a variable, but you cannot change
individual bytes in a string.

Ordinary string literals support `\n`, `\t`, `\r`, `\xNN`, `\\`, `\'` and `\"`.
Use triple quotes for multiline text.

```jik
lines := "first\nsecond"
multiline := """first
second"""
```

A `String` cannot contain a zero byte (NUL). The compiler rejects `\0` and
`\x00` in ordinary string literals. The character `'\0'` is valid, but
converting it with `string::from_char`, printing it (even inside a collection),
or appending it with `strbuf::append_char` stops the program with a runtime
error. Use [`bytes::ByteBuf`](../jiklib/bytes.md) to build data that may
contain zero bytes.

### 12.2 Basic string operations

Use `len` to count bytes, `[]` to read a byte as a `char`, and `concat` to join strings.
Indices start at zero. The operators `==` and `!=` compare string contents.

```jik
s := "Hello"
println(len(s))        // 5
println(s[0])          // H
println(s == "Hello")  // true
message := concat(s, ", world!")
```

**UTF-8 limitation.** Save source files as UTF-8. Jik counts, indexes and iterates over
bytes. For ASCII text, each byte is a complete character. If `s` starts with `ć`,
`s[0]` gives only the first of its two bytes. That byte alone is invalid UTF-8.
Use [`jik/utf8`](../jiklib/utf8.md) to validate a string, count Unicode code
points, or slice text without splitting a code point. Use
[`jik/textbuf`](../jiklib/textbuf.md) to build validated text one piece at a time.

### 12.3 Slicing strings

The slice `s[start:stop]` copies bytes from `start` up to but excluding `stop`.
Slicing can split a UTF-8 character even when both offsets are in bounds.

```jik
s := "Hello, world!"
prefix := s[:5]     // "Hello"
suffix := s[7:]     // "world!"
middle := s[7:12]   // "world"
whole := s[:]       // "Hello, world!"
```

A slice creates a new string in the source string's region. Invalid indices
or slice bounds abort the program. Use [`string::slice`](../jiklib/string.md) to choose
the result region or handle invalid bounds as a recoverable error.

### 12.4 Iterating over strings

A `for` loop visits each byte. With two loop variables, the first holds the byte index.

```jik
text := "Jik"
for ch in text:
    println(ch)
end

for i, ch in text:
    println(i, ": ", ch)
end
```

### 12.5 String utilities

Use [`jik/string`](../jiklib/string.md) to search and transform text.

```jik
use "jik/string"

func main():
    s := string::trim("  Hello, world!  ")
    println(string::starts_with(s, "Hello"))    // true
    println(string::replace(s, "world", "Jik")) // Hello, Jik!
end
```

Use [`jik/strbuf`](../jiklib/strbuf.md) to build a string incrementally and
[`jik/bytes`](../jiklib/bytes.md) to work with binary data.

---
