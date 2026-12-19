/* v-lex.h -- V lexical analyzer.
   Copyright (C) 2026 Free Software Foundation, Inc.

GCC is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License as published by the Free
Software Foundation; either version 3, or (at your option) any later
version.

GCC is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with GCC; see the file COPYING3.  If not see
<http://www.gnu.org/licenses/>.  */

#ifndef GCC_V_LEX_H
#define GCC_V_LEX_H

namespace vfe {

enum TokKind
{
  T_EOF,
  T_NAME,
  T_INT,
  T_FLOAT,
  T_STRING,	/* A string literal without interpolation.  */
  T_CHAR,	/* A rune literal; val holds its UTF-8 bytes.  */
  T_STR_BEGIN,	/* Text before the first ${ of an interpolated string.  */
  T_STR_MID,	/* Text between two interpolations; fmt is the previous spec.  */
  T_STR_END,	/* Text after the last interpolation; fmt is its spec.  */
  T_AT_NAME,	/* @FN, @LINE, ... ; val is the name without the @.  */
  T_HASH_LINE,	/* A # directive line; val is the text after #.  */
  T_ATTR_OPEN,	/* @[ */
  T_DOLLAR,	/* $ */

  T_LPAREN, T_RPAREN, T_LBRACE, T_RBRACE, T_LBRACKET, T_RBRACKET,
  T_HASH_LBRACKET,	/* #[ */
  T_COMMA, T_SEMI, T_COLON, T_DOT, T_DOTDOT, T_ELLIPSIS, T_QUESTION,
  T_NOT, T_NOT_IN, T_NOT_IS,
  T_PLUS, T_MINUS, T_STAR, T_SLASH, T_PERCENT, T_POW,
  T_AMP, T_PIPE, T_CARET, T_TILDE,
  T_SHL, T_SHR, T_USHR,
  T_AND, T_OR, T_ARROW,
  T_EQ, T_NE, T_LT, T_LE, T_GT, T_GE,
  T_ASSIGN, T_DECL_ASSIGN,
  T_PLUS_ASSIGN, T_MINUS_ASSIGN, T_STAR_ASSIGN, T_SLASH_ASSIGN,
  T_PERCENT_ASSIGN, T_POW_ASSIGN, T_AMP_ASSIGN, T_PIPE_ASSIGN,
  T_CARET_ASSIGN, T_SHL_ASSIGN, T_SHR_ASSIGN, T_USHR_ASSIGN,
  T_AND_ASSIGN, T_OR_ASSIGN,
  T_INC, T_DEC,

  /* Keywords.  */
  K_FIRST_KEYWORD,
  K_AS = K_FIRST_KEYWORD, K_ASM, K_ASSERT, K_ATOMIC, K_BREAK, K_CONST,
  K_CONTINUE, K_DEFER, K_DUMP, K_ELSE, K_ENUM, K_FALSE, K_FN, K_FOR, K_GO,
  K_GOTO, K_IF, K_IMPORT, K_IN, K_INTERFACE, K_IS, K_ISREFTYPE, K_LOCK,
  K_MATCH, K_MODULE, K_MUT, K_NIL, K_NONE, K_OR, K_PUB, K_RETURN, K_RLOCK,
  K_SELECT, K_SHARED, K_SIZEOF, K_SPAWN, K_STATIC, K_STRUCT, K_TRUE, K_TYPE,
  K_TYPEOF, K_UNION, K_UNSAFE, K_VOLATILE, K_GLOBAL, K_OFFSETOF, K_LIKELY,
  K_UNLIKELY,
  K_LAST_KEYWORD
};

struct Token
{
  TokKind kind;
  location_t loc;
  std::string val;
  std::string fmt;
  bool nl_before;
  char str_kind;	/* 'r' for r'', 'c' for c'', 0 otherwise.  */
  /* Byte offset of the end of the token in its file.  */
  size_t end = 0;
  /* The quote of a string token.  */
  char quote = 0;
};

/* The text of a file that was lexed.  */
const std::string *source_text (const std::string &filename);

const char *tok_kind_name (TokKind k);
bool tok_is_keyword (TokKind k);
/* Whether NAME is the spelling of a keyword.  */
bool keyword_name_p (const std::string &name);

/* Lex the whole contents of FILENAME (BUF, LEN bytes) into TOKS.
   Registers the file with the line map.  Returns false on errors.  */
bool lex_file (const char *filename, const char *buf, size_t len,
	       std::vector<Token> &toks);

/* Decode a single UTF-8 code point from S, storing its length in *LEN.  */
unsigned utf8_decode (const unsigned char *s, size_t avail, int *len);
/* Append the UTF-8 encoding of CP to OUT.  */
void utf8_append (std::string &out, unsigned cp);

} // namespace vfe

#endif /* GCC_V_LEX_H */
