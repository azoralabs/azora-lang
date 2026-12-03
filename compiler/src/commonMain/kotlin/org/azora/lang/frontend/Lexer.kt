/*
 * Copyright 2026 AzoraLabs
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

package org.azora.lang.frontend

import org.azora.lang.Sha256
import org.azora.lang.CaseProbe
import org.azora.lang.backend.fsWriteText
import org.azora.lang.backend.osEnvVar

/**
 * Lexer (tokenizer) for the Azora language.
 *
 * Converts raw source text into a list of [Token]s. The lexer handles:
 * - Keywords and identifiers
 * - Integer and floating-point literals
 * - String literals with escape sequences (`\n`, `\t`, `\r`, `\\`, `\"`)
 * - Single-line (`//`) and nested block (`/* */`) comments
 * - Significant newlines as statement terminators (suppressed inside brackets)
 * - All operator and delimiter tokens defined in [TokenType]
 *
 * @param source the complete source text to tokenize
 */
class Lexer(private val source: String) {

    init {
        // The C++ port's corpus recorder (CPP_PORT_PLAN.md §13): inert unless
        // AZORA_RECORD_SOURCES names a directory, where every lexed source is saved by hash.
        recordDirectory?.let { fsWriteText("$it/${Sha256.hex(source)}.az", source, append = false) }
        CaseProbe.current?.lexed(source)
    }

    private val tokens = mutableListOf<Token>()
    private var start = 0
    private var current = 0
    private var line = 1
    private var column = 1
    private var startColumn = 1
    private var bracketDepth = 0

    /** Bracket depth saved at each open brace, restored at its match. */
    private val enclosingBracketDepths = ArrayDeque<Int>()

    companion object {
        private val recordDirectory: String? = osEnvVar("AZORA_RECORD_SOURCES")?.takeIf { it.isNotEmpty() }

        /** Longest first, so `uL` is never read as `u` followed by a name. */
        private val WIDTH_SUFFIXES = listOf(
            WidthSuffix("ub", "UByte", hexDigit = true),
            WidthSuffix("us", "UShort"),
            WidthSuffix("uL", "ULong"),
            WidthSuffix("uc", "UCent", hexDigit = true),
            WidthSuffix("u", "UInt"),
            WidthSuffix("b", "Byte", hexDigit = true),
            WidthSuffix("s", "Short"),
            WidthSuffix("L", "Long"),
            WidthSuffix("c", "Cent", hexDigit = true),
            WidthSuffix("f", "Float", hexDigit = true),
            WidthSuffix("D", "Quad"),
        )
        private val keywords = AzoraSyntaxVocabulary.reservedKeywords
    }

    /**
     * Scans the entire source text and returns the resulting token list.
     *
     * The returned list always ends with a [TokenType.EOF] token.
     *
     * @return the list of tokens produced from the source
     */

    /** Token types that make a trailing newline a continuation, not a terminator. */
    private val continuationTypes = setOf(
        TokenType.PLUS, TokenType.MINUS, TokenType.STAR, TokenType.SLASH, TokenType.PERCENT,
        TokenType.AND_AND, TokenType.OR_OR,
        TokenType.EQUAL_EQUAL, TokenType.BANG_EQUAL,
        TokenType.LESS, TokenType.LESS_EQUAL, TokenType.GREATER, TokenType.GREATER_EQUAL,
        TokenType.AMP, TokenType.PIPE, TokenType.CARET,
        TokenType.SHIFT_LEFT, TokenType.SHIFT_RIGHT,
        TokenType.EQUAL, TokenType.COMMA, TokenType.DOT, TokenType.ARROW, TokenType.FAT_ARROW,
        TokenType.QMARK_QMARK
    )

    private fun shouldEmitNewline(): Boolean {
        if (tokens.isEmpty()) return false
        val last = tokens.last().type
        // `x.&` is a complete shared borrow, never a bitwise-and waiting for its
        // right side: `let r: T& = x.&` ends its line like any other statement.
        if (last == TokenType.AMP && tokens.getOrNull(tokens.size - 2)?.type == TokenType.DOT) return true
        return last != TokenType.NEWLINE && last !in continuationTypes
    }

    fun tokenize(): List<Token> {
        while (!isAtEnd()) {
            start = current
            startColumn = column
            scanToken()
        }
        tokens.add(Token(TokenType.EOF, "", line, column))
        return tokens
    }

    private fun scanToken() {
        when (val c = advance()) {
            '(' -> { bracketDepth++; addToken(TokenType.L_PAREN) }
            ')' -> { if (bracketDepth > 0) bracketDepth--; addToken(TokenType.R_PAREN) }
            // A brace opens a statement block, where newlines separate statements
            // again even inside an enclosing `(`/`[`. Without resetting the depth a
            // lambda written inline as an argument - `run({ a() \n b() })` - would
            // have its newlines swallowed by the call's parentheses and its
            // statements joined into one expression.
            '{' -> { enclosingBracketDepths.addLast(bracketDepth); bracketDepth = 0; addToken(TokenType.L_BRACE) }
            '}' -> { bracketDepth = enclosingBracketDepths.removeLastOrNull() ?: 0; addToken(TokenType.R_BRACE) }
            '[' -> { bracketDepth++; addToken(TokenType.L_BRACKET) }
            ']' -> { if (bracketDepth > 0) bracketDepth--; addToken(TokenType.R_BRACKET) }
            ',' -> addToken(TokenType.COMMA)
            ';' -> addToken(TokenType.SEMICOLON)
            '@' -> addToken(TokenType.AT)
            '.' -> when {
                match('.') -> if (match('.')) addToken(TokenType.ELLIPSIS) else addToken(if (match('<')) TokenType.DOT_DOT_LESS else TokenType.DOT_DOT)
                else -> addToken(TokenType.DOT)
            }
            ':' -> addToken(if (match(':')) TokenType.DOUBLE_COLON else TokenType.COLON)
            '+' -> addToken(if (match('=')) TokenType.PLUS_EQUAL else if (match('+')) TokenType.PLUS_PLUS else TokenType.PLUS)
            '*' -> addToken(if (match('=')) TokenType.STAR_EQUAL else TokenType.STAR)
            '%' -> addToken(if (match('=')) TokenType.PERCENT_EQUAL else TokenType.PERCENT)
            '!' -> addToken(if (match('=')) TokenType.BANG_EQUAL else TokenType.BANG)
            '=' -> when {
                match('=') -> addToken(TokenType.EQUAL_EQUAL)
                match('>') -> addToken(TokenType.FAT_ARROW)
                else -> addToken(TokenType.EQUAL)
            }
            '<' -> when {
                // `<=>` is read before `<=`: maximal munch. Nothing else in the
                // grammar produces `<`, `=`, `>` in sequence, so this takes no
                // existing spelling away.
                match('>') -> addToken(TokenType.EXCHANGE)
                match('=') -> addToken(if (match('>')) TokenType.SPACESHIP else TokenType.LESS_EQUAL)
                match('<') -> addToken(if (match('=')) TokenType.SHIFT_LEFT_EQUAL else TokenType.SHIFT_LEFT)
                else -> addToken(TokenType.LESS)
            }
            '>' -> when {
                source.getOrNull(current) == '.' && source.getOrNull(current + 1) == '.' -> { advance(); advance(); addToken(TokenType.GREATER_DOT_DOT) }
                match('=') -> addToken(TokenType.GREATER_EQUAL)
                match('>') -> addToken(if (match('=')) TokenType.SHIFT_RIGHT_EQUAL else TokenType.SHIFT_RIGHT)
                else -> addToken(TokenType.GREATER)
            }
            '&' -> when {
                match('&') -> addToken(TokenType.AND_AND)
                match('=') -> addToken(TokenType.AMP_EQUAL)
                else -> addToken(TokenType.AMP)
            }
            '|' -> when {
                match('|') -> addToken(TokenType.OR_OR)
                match('=') -> addToken(TokenType.PIPE_EQUAL)
                else -> addToken(TokenType.PIPE)
            }
            '^' -> addToken(if (match('=')) TokenType.CARET_EQUAL else TokenType.CARET)
            '~' -> addToken(TokenType.TILDE)   // unary bitwise complement; `+` concatenates
            '?' -> scanNullableOp()
            '-' -> when {
                match('>') -> addToken(TokenType.ARROW)
                match('=') -> addToken(TokenType.MINUS_EQUAL)
                match('-') -> addToken(TokenType.MINUS_MINUS)
                else -> addToken(TokenType.MINUS)
            }
            '/' -> {
                when {
                    match('/') -> while (!isAtEnd() && peek() != '\n') advance()
                    match('*') -> skipBlockComment()
                    match('=') -> addToken(TokenType.SLASH_EQUAL)
                    else -> addToken(TokenType.SLASH)
                }
            }
            '"' -> {
                // Triple-quoted raw string `"""…"""` vs. regular `"…"`.
                if (!isAtEnd(1) && source[current] == '"' && !isAtEnd(2) && source[current + 1] == '"') {
                    scanRawString()
                } else {
                    scanString()
                }
            }
            '\'' -> scanCharLiteral()
            '\n' -> {
                if (bracketDepth <= 0 && shouldEmitNewline()) {
                    addToken(TokenType.NEWLINE)
                }
                line++; column = 1
            }
            '\r' -> {
                if (!isAtEnd() && peek() == '\n') advance()
                if (bracketDepth <= 0 && shouldEmitNewline()) {
                    addToken(TokenType.NEWLINE)
                }
                line++; column = 1
            }
            ' ', '\t' -> {}
            else -> when {
                c.isDigit() -> scanNumber()
                c.isLetter() || c == '_' || c == '$' -> scanIdentifier()
                else -> error("Unexpected character '$c' at line $line")
            }
        }
    }

    /**
     * Scans a triple-quoted raw string `"""…"""`. The content is taken literally -
     * backslash escapes are NOT processed and newlines are preserved - until the
     * closing `"""`. Emitted as a normal [TokenType.STRING_LITERAL] so the parser
     * and all backends (which already escape string values) handle it unchanged.
     *
     * The opening `"` has already been consumed by [scanToken]; this consumes the
     * remaining two `"` of the opening delimiter.
     */
    private fun scanRawString() {
        advance() // second '"' of opening delimiter
        advance() // third '"' of opening delimiter
        val sb = StringBuilder()
        while (!isAtEnd()) {
            if (peek() == '"' && !isAtEnd(1) && source[current + 1] == '"' &&
                !isAtEnd(2) && source[current + 2] == '"') {
                advance(); advance(); advance() // closing """
                tokens.add(Token(TokenType.STRING_LITERAL, source.substring(start, current), line, startColumn, sb.toString()))
                return
            }
            val c = advance()
            if (c == '\n') { line++; column = 1 }
            sb.append(c)
        }
        error("Unterminated raw string at line $line")
    }

    private fun scanString() {
        val sb = StringBuilder()
        val parts = mutableListOf<StringPart>()
        var hasInterpolation = false

        fun flushLiteral() {
            if (sb.isNotEmpty()) {
                parts.add(StringPart.Literal(sb.toString()))
                sb.clear()
            }
        }

        while (!isAtEnd() && peek() != '"') {
            when {
                peek() == '\\' -> {
                    advance() // consume backslash
                    when (val escaped = if (!isAtEnd()) advance() else ' ') {
                        'b' -> sb.append('\b')
                        'f' -> sb.append('\u000C')
                        'n' -> sb.append('\n')
                        't' -> sb.append('\t')
                        'r' -> sb.append('\r')
                        '0' -> sb.append('\u0000')
                        '\\' -> sb.append('\\')
                        '"' -> sb.append('"')
                        '/' -> sb.append('/')
                        '$' -> sb.append('$')
                        else -> error("Unknown escape sequence '\\$escaped' in string literal at line $line")
                    }
                }
                peek() == '$' -> {
                    hasInterpolation = true
                    flushLiteral()
                    advance() // consume '$'
                    if (!isAtEnd() && peek() == '{') {
                        advance() // consume '{'
                        val exprSrc = StringBuilder()
                        var depth = 1
                        while (!isAtEnd() && depth > 0) {
                            val c = advance()
                            if (c == '\n') { line++; column = 1 }
                            when {
                                c == '{' -> depth++
                                c == '}' -> { depth--; if (depth == 0) break }
                            }
                            if (depth > 0) exprSrc.append(c)
                        }
                        if (depth > 0) error("Unterminated interpolation in string at line $line")
                        parts.add(StringPart.Expr(exprSrc.toString()))
                    } else {
                        // $identifier
                        val ident = StringBuilder()
                        while (!isAtEnd() && (peek().isLetterOrDigit() || peek() == '_')) {
                            ident.append(advance())
                        }
                        if (ident.isEmpty()) {
                            sb.append('$') // lone '$' - treat as literal
                        } else {
                            parts.add(StringPart.Expr(ident.toString()))
                        }
                    }
                }
                else -> {
                    val ch = advance()
                    if (ch == '\n') { line++; column = 1 }
                    sb.append(ch)
                }
            }
        }
        if (isAtEnd()) error("Unterminated string at line $line")
        advance() // closing "
        val lexeme = source.substring(start, current)
        if (hasInterpolation) {
            flushLiteral()
            tokens.add(Token(TokenType.INTERPOLATED_STRING, lexeme, line, startColumn, parts))
        } else {
            tokens.add(Token(TokenType.STRING_LITERAL, lexeme, line, startColumn, sb.toString()))
        }
    }

    /**
     * Scans a `?`-led operator. Beyond the plain nullable marker (`?`), this
     * recognizes the null-conditional compound assignment operators
     * (`?=` `?+=` `?-=` `?*=` `?/=` `?%=`) and the null-conditional
     * increment/decrement operators (`?++` `?--`), as well as `??` and `?.`.
     *
     * The leading `?` has already been consumed by [scanToken] when this is
     * called, so [start] points at it and [current] is just past it.
     */
    private fun scanNullableOp() {
        when {
            match('?') -> addToken(TokenType.QMARK_QMARK)
            match('.') -> addToken(TokenType.QMARK_DOT)
            match('=') -> addToken(TokenType.QMARK_EQUAL)
            match('!') -> addToken(TokenType.QMARK_BANG)
            !isAtEnd() && peek() in "+-*/%" -> {
                val opChar = peek()
                val afterOp = if (!isAtEnd(1)) source[current + 1] else ' '
                when {
                    // ?+= ?-= ?*= ?/= ?%=  - compound null-conditional assignment
                    afterOp == '=' -> {
                        advance() // op char
                        advance() // '='
                        addToken(when (opChar) {
                            '+' -> TokenType.QMARK_PLUS_EQUAL
                            '-' -> TokenType.QMARK_MINUS_EQUAL
                            '*' -> TokenType.QMARK_STAR_EQUAL
                            '/' -> TokenType.QMARK_SLASH_EQUAL
                            '%' -> TokenType.QMARK_PERCENT_EQUAL
                            else -> error("unreachable nullable compound op")
                        })
                    }
                    // ?++ / ?-- - null-conditional inc/dec
                    opChar == '+' && afterOp == '+' -> { advance(); advance(); addToken(TokenType.QMARK_PLUS_PLUS) }
                    opChar == '-' && afterOp == '-' -> { advance(); advance(); addToken(TokenType.QMARK_MINUS_MINUS) }
                    // Lone '?' followed by an operator char that isn't part of a
                    // null-conditional op (e.g. `a ? b : c` style, or `T?` then `+`).
                    else -> addToken(TokenType.QMARK)
                }
            }
            else -> addToken(TokenType.QMARK)
        }
    }

    /**
     * `'x'` - one Unicode code point. A character above U+FFFF is written as
     * itself (two UTF-16 units in the source text); a surrogate, written as
     * `'\uD800'`, is not a code point a `Char` can hold.
     */
    private fun scanCharLiteral() {
        if (isAtEnd()) error("Unterminated character literal at line $line")
        val cp: Int
        if (peek() == '\\') {
            advance() // consume '\'
            if (isAtEnd()) error("Unterminated character literal at line $line")
            cp = when (val esc = advance()) {
                'b' -> 0x08
                'f' -> 0x0C
                'n' -> 0x0A
                't' -> 0x09
                'r' -> 0x0D
                '\\' -> '\\'.code
                '\'' -> '\''.code
                '"' -> '"'.code
                '/' -> '/'.code
                '0' -> 0
                'u' -> {
                    val hex = StringBuilder()
                    repeat(4) {
                        if (isAtEnd()) error("Incomplete \\u escape in character literal at line $line")
                        hex.append(advance())
                    }
                    hex.toString().toInt(16)
                }
                else -> error("Unknown escape sequence '\\$esc' in character literal at line $line")
            }
        } else {
            val first = advance()
            cp = if (first.isHighSurrogate() && !isAtEnd() && peek().isLowSurrogate()) {
                0x10000 + ((first.code - 0xD800) shl 10) + (advance().code - 0xDC00)
            } else first.code
        }
        if (!CodePoints.isScalar(cp)) {
            error("character literal U+${cp.toString(16).uppercase().padStart(4, '0')} at line $line is not a Unicode scalar value")
        }
        if (isAtEnd() || peek() != '\'') error("Unterminated character literal at line $line")
        advance() // closing '
        tokens.add(Token(TokenType.CHAR_LITERAL, source.substring(start, current), line, startColumn, cp))
    }

    private fun scanNumber() {
        var base = 10
        var isHex = false

        // Check for base prefix: 0x, 0o, 0b
        if (source[start] == '0' && !isAtEnd()) {
            when {
                !isAtEnd() && (peek() == 'x' || peek() == 'X') -> { advance(); base = 16; isHex = true }
                !isAtEnd() && (peek() == 'o' || peek() == 'O') -> { advance(); base = 8 }
                !isAtEnd() && (peek() == 'b' || peek() == 'B') -> { advance(); base = 2 }
            }
        }

        // Scan integer digits (with underscores)
        when (base) {
            16 -> while (!isAtEnd() && (peek().isHexDigit() || peek() == '_')) advance()
            8 -> while (!isAtEnd() && ((peek() in '0'..'7') || peek() == '_')) advance()
            2 -> while (!isAtEnd() && (peek() == '0' || peek() == '1' || peek() == '_')) advance()
            else -> while (!isAtEnd() && (peek().isDigit() || peek() == '_')) advance()
        }

        // Quad point (only for base-10). In member-access position (`obj.0.0`)
        // the previous token is DOT - scan an integer so the `.0` splits into two
        // tuple accesses instead of being swallowed as a DOUBLE_LITERAL `0.0`.
        var isFloat = false
        val afterMemberAccess = tokens.lastOrNull()?.type == TokenType.DOT
        if (base == 10 && !afterMemberAccess && !isAtEnd() && peek() == '.' && !isAtEnd(1) && source[current + 1].isDigit()) {
            isFloat = true
            advance() // consume '.'
            while (!isAtEnd() && (peek().isDigit() || peek() == '_')) advance()
        } else if (base == 10 && !afterMemberAccess && !isAtEnd() && peek() == '.' &&
            (isAtEnd(1) || (source[current + 1] != '.' && !source[current + 1].isLetter() && source[current + 1] != '_'))
        ) {
            // Trailing-dot real (`1.`, `0.`) - `.` not followed by a digit, a second
            // `.` (range `1..5`), or an identifier char (member access `5.foo`).
            isFloat = true
            advance() // consume '.'
        }

        // Scientific notation (only for base-10 floats or integers)
        if (base == 10 && !afterMemberAccess && !isAtEnd() && (peek() == 'e' || peek() == 'E')) {
            isFloat = true
            advance() // consume 'e'/'E'
            if (!isAtEnd() && (peek() == '+' || peek() == '-')) advance()
            while (!isAtEnd() && (peek().isDigit() || peek() == '_')) advance()
        }

        // Scan type suffix. The language has no width suffixes: a literal is
        // an `IntLiteral` or a `FloatLiteral` and is read at whatever width the
        // place it lands in states. They are still *scanned* so the one that
        // used to be written can be named in the error.
        scanWidthSuffix(isHex)?.let { suffix ->
            val written = source.substring(start, current)
            val bare = written.removeSuffix(suffix.lexeme)
            error(
                "a width suffix is not part of a literal at line $line: write '$bare', " +
                    "or name the width - '${suffix.width}($bare)'",
            )
        }

        val text = source.substring(start, current)
        val numText = text.replace("_", "")

        if (isFloat) {
            // Parse as floating-point
            val numericText = numText.replace("_", "")
            val value = numericText.toDouble()
            tokens.add(Token(TokenType.DOUBLE_LITERAL, text, line, startColumn, NumericLiteral(value)))
        } else {
            // Parse as integer. Values in [Long.MAX+1, ULong.MAX] (e.g. a ULong
            // MAX_VALUE literal) don't fit a signed Long, so fall back to parsing
            // them as ULong and reinterpreting the bit pattern.
            val numericText = numText.replace("_", "")
            // Values in [Long.MAX+1, ULong.MAX] (a `ULong` maximum, say) do not
            // fit a signed Long, and are carried as the bit pattern. Wider
            // still - a 128-bit `Cent` - fits nothing here at all, so the exact
            // digits travel with the literal and the value carries the low 64
            // bits for the readers that only ever look at small numbers.
            var digits: String? = null
            var magnitude: String? = null
            fun parseBits(text: String, radix: Int): Long {
                val signed = text.toLongOrNull(radix)
                if (signed != null) return signed
                // Preserve the magnitude even when its low bits fit ULong.
                // Semantic range checks cannot infer it from a negative Long.
                var decimal = "0"
                for (digit in text) {
                    var carry = digit.digitToInt(radix)
                    decimal = decimal.reversed().map { c ->
                        val next = c.digitToInt() * radix + carry
                        carry = next / 10
                        ('0'.code + next % 10).toChar()
                    }.joinToString("").let { low ->
                        var high = ""
                        while (carry != 0) { high += ('0'.code + carry % 10).toChar(); carry /= 10 }
                        low + high
                    }.reversed()
                }
                magnitude = decimal.trimStart('0').ifEmpty { "0" }
                if (text.toULongOrNull(radix) == null) digits = numericText
                return text.fold(0L) { acc, c -> acc * radix + c.digitToInt(radix) }
            }
            val value = when (base) {
                16 -> parseBits(numericText.removePrefix("0x").removePrefix("0X"), 16)
                8 -> parseBits(numericText.removePrefix("0o").removePrefix("0O"), 8)
                2 -> parseBits(numericText.removePrefix("0b").removePrefix("0B"), 2)
                else -> parseBits(numericText, 10)
            }
            tokens.add(
                Token(TokenType.INT_LITERAL, text, line, startColumn, NumericLiteral(value, digits, magnitude)),
            )
        }
    }


    /**
     * A suffix the language used to have, and what it used to mean.
     *
     * Only for the error: a literal takes its width from where it lands, so
     * `4L` is `4` and the `Long` is stated by the binding it goes into.
     */
    private class WidthSuffix(val lexeme: String, val width: String, val hexDigit: Boolean = false)

    /**
     * The width suffix written after a number, or null when there is none.
     *
     * The language has none: a literal is an `__int` or a `__float` and is read
     * at whatever width the place it lands in states. They are still recognised
     * so the one that was written can be named in the error, which is the only
     * reason this knows them.
     *
     * `b`, `c` and `f` are hex digits, so in a hex literal they are part of the
     * number rather than a suffix.
     */
    private fun scanWidthSuffix(isHex: Boolean): WidthSuffix? {
        val found = WIDTH_SUFFIXES.firstOrNull { candidate ->
            if (isHex && candidate.hexDigit) return@firstOrNull false
            if (!matchesAhead(candidate.lexeme)) return@firstOrNull false
            // `4uL` ends the number; `4until` is `4` and a name.
            val after = current + candidate.lexeme.length
            after >= source.length || !source[after].isLetterOrDigit()
        } ?: return null
        repeat(found.lexeme.length) { advance() }
        column += found.lexeme.length - 1
        return found
    }

    private fun matchesAhead(lexeme: String): Boolean {
        if (current + lexeme.length > source.length) return false
        for (i in lexeme.indices) if (source[current + i] != lexeme[i]) return false
        return true
    }

    private fun Char.isHexDigit(): Boolean =
        this in '0'..'9' || this in 'a'..'f' || this in 'A'..'F'

    private fun scanIdentifier() {
        while (!isAtEnd() && (peek().isLetterOrDigit() || peek() == '_' || peek() == '$')) advance()
        val text = source.substring(start, current)
        addToken(keywords[text] ?: TokenType.IDENTIFIER)
    }

    private fun skipBlockComment() {
        var depth = 1
        while (!isAtEnd() && depth > 0) {
            when {
                peek() == '/' && !isAtEnd(1) && source[current + 1] == '*' -> { advance(); advance(); depth++ }
                peek() == '*' && !isAtEnd(1) && source[current + 1] == '/' -> { advance(); advance(); depth-- }
                peek() == '\n' -> { advance(); line++; column = 1 }
                else -> advance()
            }
        }
    }

    private fun addToken(type: TokenType) {
        tokens.add(Token(type, source.substring(start, current), line, startColumn))
    }

    private fun advance(): Char {
        val c = source[current++]
        column++
        return c
    }
    private fun peek(): Char = source[current]
    private fun isAtEnd(offset: Int = 0) = current + offset >= source.length
    private fun match(expected: Char): Boolean {
        if (isAtEnd() || source[current] != expected) return false
        current++
        column++
        return true
    }
}
