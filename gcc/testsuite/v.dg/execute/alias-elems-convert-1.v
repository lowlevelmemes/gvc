// { dg-do run }
// { dg-output-file "alias-elems-convert-1.out" }

type Token = string
type Tokens = []string

type StrMap = map[string]string

fn take_tokens(data Tokens) string {
	return data.join(',')
}

fn take_array_of_token(data []Token) string {
	return data.join('|')
}

fn take_fixed(data [2]string) string {
	return '${data[0]}-${data[1]}'
}

fn take_strmap(m StrMap) int {
	return m.len
}

fn make_tokens() Tokens {
	mut tokens := []Token{}
	tokens << Token('hello')
	return tokens
}

fn main() {
	// Arrays, fixed arrays and maps of elements under other aliases are
	// the same, as with the official compiler.
	mut tokens := []Token{}
	tokens << Token('hello')
	tokens << Token('world')
	println(take_tokens(tokens))
	println(take_array_of_token(Tokens(['x', 'y'])))
	println(take_fixed([Token('a'), Token('b')]!))
	m := {
		'k': Token('v')
	}
	println(take_strmap(m))
	println(make_tokens())
	mut t2 := Tokens([])
	t2 = tokens
	println(t2.len)
}
