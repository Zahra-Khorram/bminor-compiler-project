# B-Minor — Lexical rules and grammar (Phase 1)

## 1. Lexical specification

| Category | Regular expression | Notes |
|---|---|---|
| Keyword | `array\|boolean\|char\|else\|for\|function\|if\|integer\|print\|return\|string\|void\|while` | finite set, checked **before** identifiers |
| Boolean literal | `true\|false` | also checked before identifiers |
| Identifier | `[a-zA-Z_][a-zA-Z0-9_]*` | |
| Integer literal | `0\|[1-9][0-9]*` | leading zeros (`00123`) and `12abc` are INVALID |
| String literal | `"([^"\\\n]\|\\[ntr\\"'0])*"` | bad escape / missing `"` → INVALID |
| Character literal | `'([^'\\\n]\|\\[ntr\\"'0])'` | exactly one character or escape |
| Operator | `+ - * / % ^ = ! < > == != <= >= && \|\| ++ --` | |
| Delimiter | `; , ( ) { } [ ] :` | |
| Single-line comment | `//[^\n]*` | discarded (kept as COMMENT for highlighting) |
| Block comment | `/\*([^*]\|\*+[^*/])*\*+/` | not nested; unterminated → INVALID |
| Whitespace | `[ \t\r\n]+` | tracked for line/column, then discarded |

### Disambiguation rules
1. **Longest match (maximal munch):** `<=` is one token, never `<` `=`; likewise `==`, `!=`, `>=`, `&&`, `||`, `++`, `--`.
   Implemented by trying the two-character operator set before single characters.
2. **Keyword before identifier:** a word is scanned as an identifier-shaped lexeme, then looked up
   in the keyword set. `return` → `KEYWORD`, `returnValue` → `IDENT`.
3. **Comments before operators:** `//` and `/*` are tested before `/`.

### Error handling in the Lexer
- Unknown character (`@`, `#`, `$`, a UTF-8 character...) → one `INVALID` token + error with line:column; scanning resumes right after it.
- A lone `&` or `|` → `INVALID` with a "did you mean `&&`?" hint.
- Unterminated string / char literal → `INVALID` up to end of line.
- Unterminated block comment → `INVALID` reported at the position where the comment **starts**.

## 2. Grammar (EBNF)

```ebnf
program        ::= { declaration } EOF

declaration    ::= IDENT ':' ( function_rest | type [ '=' expr ] ';' )
function_rest  ::= 'function' type '(' [ params ] ')' ( ';' | '=' block )
params         ::= param { ',' param }
param          ::= IDENT ':' type

type           ::= 'integer' | 'boolean' | 'char' | 'string' | 'void'
                 | 'array' '[' [ expr ] ']' type
                 | 'function' type '(' [ params ] ')'

block          ::= '{' { statement } '}'
statement      ::= declaration            (* starts with IDENT ':'  -> LL(2) *)
                 | block
                 | if_stmt | while_stmt | for_stmt
                 | return_stmt | print_stmt
                 | expr ';'
                 | ';'
if_stmt        ::= 'if' '(' expr ')' statement [ 'else' statement ]
while_stmt     ::= 'while' '(' expr ')' statement
for_stmt       ::= 'for' '(' [ expr ] ';' [ expr ] ';' [ expr ] ')' statement
return_stmt    ::= 'return' [ expr ] ';'
print_stmt     ::= 'print' expr { ',' expr } ';'

expr           ::= assignment
assignment     ::= logical_or [ '=' assignment ]          (* target: IDENT or index *)
logical_or     ::= logical_and { '||' logical_and }
logical_and    ::= equality    { '&&' equality }
equality       ::= relational  { ( '==' | '!=' ) relational }
relational     ::= additive    { ( '<' | '<=' | '>' | '>=' ) additive }
additive       ::= multiplicative { ( '+' | '-' ) multiplicative }
multiplicative ::= exponent    { ( '*' | '/' | '%' ) exponent }
exponent       ::= unary [ '^' exponent ]                 (* right-associative *)
unary          ::= ( '-' | '!' ) unary | postfix
postfix        ::= primary { '[' expr ']' | '(' [ args ] ')' | '++' | '--' }
args           ::= expr { ',' expr }
primary        ::= INT | BOOL | STRING | CHAR | IDENT
                 | '(' expr ')'
                 | '{' [ expr { ',' expr } ] '}'          (* array literal *)
```

### Precedence (high → low)
`() [] f()  ++ --` › `- !` (unary) › `^` › `* / %` › `+ -` › `< <= > >=` › `== !=` › `&&` › `||` › `=`

### Parsing strategy
Predictive **recursive-descent (LL)** parser: one function per non-terminal.

- **Left recursion:** the grammar has none. Left-associative operator levels are written
  as iteration `{ op next }`, so no left recursion has to be removed.
- **Lookahead:** LL(1) everywhere except one spot: a statement starting with `IDENT` is a
  declaration if the next token is `:` (LL(2)), otherwise an expression.
- **Dangling else:** `else` binds to the nearest `if` (the `[ 'else' statement ]` is consumed greedily).

## 3. Error recovery (Panic-Mode)
On a syntax error the parser records `file:line:col: syntax error: ...`, then discards
tokens until a synchronization point:

| Sync token | Action |
|---|---|
| `;` | consumed, parsing resumes after it |
| `}` | not consumed (it closes the current block) |
| `if while for return print` | not consumed |
| `IDENT :` (start of a declaration) | not consumed |

Missing closers (`;` `)` `]` `}`) are reported but do **not** abort the statement
("soft expect"), which gives a single, accurate message per mistake. At most one error is
reported per token, and errors caused by an already-reported `INVALID` token are suppressed.
