# Memory Description Language Parser Project

This project is a small compiler front end for a Memory Description Language (MDL). The input looks like a configuration file, but under the hood it is treated like a real language: first it is scanned into tokens, then parsed into a syntax tree, and finally checked for semantic mistakes such as duplicate regions, missing fields, or overlapping address ranges.

I built it this way on purpose. A lot of student parser projects stop at "the grammar works," but that never felt complete to me. I wanted this one to show the actual flow of a compiler front end: lexical analysis, parsing, AST construction, and semantic validation.

## What this project does

Given an `.mdl` file like this:

```mdl
memory RAM {
  base = 0x20000000;
  size = 0x20000;
  type = "rw";
}
```

the compiler:

1. reads the source file,
2. breaks it into tokens using Flex,
3. parses the token stream using a Bison-generated LALR parser,
4. builds an Abstract Syntax Tree (AST),
5. checks semantic rules such as required properties and overlap errors,
6. reports either success or detailed diagnostics.

## Build and run

```bash
make
./build/mdlc tests/valid.mdl
./build/mdlc tests/invalid.mdl
make test
make web-demo
```

## How parsing happens in this project

There is a tendency to talk about parsing as if it is one single step, but in practice it is a chain of smaller decisions.

### 1. Lexical analysis

The lexer lives in `src/lexer.l`. Its job is to read raw characters and group them into meaningful tokens like:

- `MEMORY`
- `IDENT`
- `NUMBER`
- `STRING`
- punctuation such as `{`, `}`, `=`, `;`

This phase is where regular expressions shine. Token patterns are local and regular in structure. For example:

- identifiers follow a character pattern,
- numbers match decimal or hexadecimal forms,
- comments and whitespace can be skipped cleanly.

Flex takes these regex rules and generates a scanner that behaves like a deterministic finite automaton.

### 2. Syntax analysis

The parser lives in `src/parser.y`. It does not care about raw characters anymore; it consumes tokens from the lexer and checks whether they fit the grammar of the language.

For this project, the parser answers questions like:

- does a `memory` block begin in the right way?
- are properties appearing in a valid structural position?
- does the full file match the start symbol of the grammar?

When a rule reduces successfully, the parser also builds AST nodes. That means parsing is doing two jobs here:

- recognizing valid structure,
- constructing an internal tree representation.

### 3. AST construction

The AST is the cleaned-up structural form of the source file. It strips away punctuation and keeps the meaning:

- a program has blocks,
- a block has a name and properties,
- each property has a kind and a value.

This representation is easier to work with than raw tokens because later stages can reason about the program without worrying about braces and semicolons.

### 4. Semantic analysis

After parsing, the source may still be syntactically valid but logically wrong. That is where `src/semantic.c` comes in.

Examples of semantic checks in this project:

- missing required properties like `base`, `size`, or `type`,
- duplicate properties inside one block,
- duplicate memory block names,
- invalid permission strings,
- overlapping memory ranges.

This is an important distinction: parsing checks structure, while semantic analysis checks meaning.

## CFG vs regular expressions

This is one of the main ideas behind the project.

### Where regex is enough

Regular expressions are great for tokenization. They work well when the pattern depends only on local character structure.

Examples:

- "this is an identifier"
- "this is a hex number"
- "this is a string literal"
- "this is whitespace or a comment"

That is exactly why the lexer is built with regex rules in Flex.

### Where regex stops being enough

Regular expressions are not a good fit for nested grammatical structure. Once you need relationships like:

- balanced braces,
- repeated blocks with internal rules,
- recursive structure,
- ordered composition of language constructs,

you want a context-free grammar.

In simple terms, regex is good at spotting words; CFG is good at understanding sentences.

## Why CFG is used for grammar parsing

A context-free grammar is a natural way to describe programming-language structure because it can express recursive patterns.

This project uses productions such as:

```text
program    -> block_list
block_list -> block_list block | block
block      -> MEMORY IDENT '{' prop_list '}'
prop_list  -> prop_list prop | prop
prop       -> BASE '=' NUMBER ';'
           | SIZE '=' NUMBER ';'
           | TYPE '=' STRING ';'
           | ALIAS '=' STRING ';'
```

That recursive shape is the key. It lets the language say "a program is made of blocks" and "a block is made of properties" in a form a parser generator can understand.

If I tried to force the full grammar into plain regex rules, the description would become fragile and misleading very quickly. Regex can help recognize tokens, but CFG is what gives the language its structure.

## LR, LALR, and why I used LALR here

This parser is built with Bison, and Bison generates a bottom-up parser.

### What LR means

LR stands for:

- `L`: scan input from left to right,
- `R`: produce a rightmost derivation in reverse.

An LR parser reads tokens, shifts them onto a stack, and reduces them using grammar rules when it sees a recognizable pattern.

Donald Knuth introduced LR parsing as a very powerful deterministic parsing method. Full canonical LR(1) parsing is expressive, but the parsing tables can become quite large.

### What LALR means

LALR stands for Look-Ahead LR. The version commonly used in tools like Yacc and Bison is LALR(1).

Frank DeRemer's key idea was to merge compatible LR(1) states so the parser keeps much of LR's power without carrying around the full size of a canonical LR table.

### LR vs LALR

Canonical LR(1):

- more precise,
- larger parsing tables,
- better separation of parser states,
- often overkill for a compact teaching language.

LALR(1):

- smaller tables,
- widely supported by parser generators,
- strong enough for many real languages and course projects,
- easier to work with in practice.

### Why I chose LALR for this project

I used LALR because it hits the practical sweet spot.

- The grammar for MDL is structured and small.
- Bison handles LALR very naturally.
- The generated tables stay compact.
- It is easier to inspect and explain in an academic project.

In short, full LR would have been possible, but not especially useful here. LALR gave me the strength I needed without making the parser machinery unnecessarily heavy.

## NFA, DFA, and how they connect to the lexer

Before parsing even begins, the lexer depends on finite automata theory.

### NFA

NFA stands for Nondeterministic Finite Automaton. It is usually easier to build an NFA directly from a regular expression.

One of the best-known constructions here is Thompson's construction, named after Ken Thompson. It converts a regular expression into an equivalent NFA.

### DFA

DFA stands for Deterministic Finite Automaton. A DFA has exactly one next move for each state and input symbol, which makes it efficient for scanning input.

The classic conversion from NFA to DFA is the subset construction, associated with Michael Rabin and Dana Scott.

### Minimization

Once you have a DFA, you can often reduce it further by merging equivalent states.

Important names connected with this area include:

- John Myhill
- Anil Nerode
- John Hopcroft

The Myhill-Nerode theorem gives the theoretical basis for state minimization, and Hopcroft is well known for an efficient DFA minimization algorithm.

### Why this matters in the project

You do not manually write the DFA in `lexer.l`, but the theory is still there underneath:

- you describe tokens using regex,
- the tool translates those patterns into automata,
- the resulting scanner runs efficiently over the source code.

So even though the parser gets more attention, the lexer already stands on top of serious formal language theory.

## A short note on some of the people behind these ideas

These names come up repeatedly in compiler theory for good reason:

- Noam Chomsky: context-free grammars and the broader hierarchy of formal languages
- John Backus and Peter Naur: notation for writing grammars, especially BNF
- Donald Knuth: LR parsing
- Frank DeRemer: LALR parsing
- Ken Thompson: regex-to-NFA construction
- Michael Rabin and Dana Scott: NFA-to-DFA subset construction
- John Hopcroft: efficient DFA minimization
- John Myhill and Anil Nerode: the theorem used to reason about distinguishable DFA states

I did not want the README to turn into a history lecture, but giving credit matters because a lot of what we call "parser tools" today rests on decades of careful theoretical work.

## Project structure

```text
src/lexer.l       Flex lexer
src/parser.y      Bison grammar
src/ast.c         AST construction and printing
src/semantic.c    semantic validation
src/main.c        driver program
tests/            sample valid and invalid inputs
web/              browser demo
scripts/          demo server
```

## Why I like this project

What I like most about this parser project is that it connects theory to something visible. Terms like regex, CFG, DFA, LR, and LALR can feel abstract when they stay inside lecture notes. Here they show up as moving parts of one working system:

- regex helps recognize tokens,
- automata power the scanner,
- CFG defines legal syntax,
- LALR parsing builds structure,
- semantic checks catch meaning-level mistakes.

That full path makes the project feel less like a toy and more like a small, honest compiler front end.
