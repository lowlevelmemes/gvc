// The functions and methods of the strings module that the official one
// has, as it has them.
module main

import strings

fn main() {
	words := ['', 'ab', 'héllo', '-12', 'MARTHA', 'MARHTA', '(V) (NOT V)', 's {{X{{Y}}}} s']
	for w in words {
		println('${w}|${strings.pad_left(w, 6, '.*')}|${strings.pad_right(w, 6, 'é-')}|${strings.center(w, 7, 'xy')}|${strings.zfill(w, 5)}|${strings.pad_left(w, 3, '')}')
		a, b, f := strings.cut(w, 'b')
		c, d, g := strings.cut_last(w, 'b')
		e, h := strings.cut_prefix(w, 'a')
		i, j := strings.cut_suffix(w, 'c')
		k, l, m := strings.cut(w, '')
		n, o, p := strings.cut_last(w, '')
		println('${a}|${b}|${f}|${c}|${d}|${g}|${e}|${h}|${i}|${j}|${k}|${l}|${m}|${n}|${o}|${p}')
		println(strings.split_after(w, ','))
		println(strings.split_after(w, ''))
		println('${strings.equal_fold(w, w.to_upper())} ${strings.last_index_any(w, 'aé,')} ${strings.last_index_any(w, '')} ${strings.contains_rune(w, `é`)}')
		println(strings.indent(w + '\nx\n', '> ', false) + '|' + strings.indent(w + '\ny', '  ', true))
		println('${strings.find_between_pair_rune(w, `(`, `)`)}|${strings.find_between_pair_rune(w, `{`, `}`)}|${strings.find_between_pair_string(w, '/*', '*/')}|${strings.find_between_pair_string(w, '{{', '}}')}|${strings.find_between_pair_string(w, '', 'x')}')
		for w2 in words {
			println('${strings.levenshtein_distance_percentage(w, w2):.4f} ${strings.dice_coefficient(w, w2):.4f} ${strings.hamming_distance(w, w2)} ${strings.hamming_similarity(w, w2):.4f} ${strings.jaro_similarity(w, w2):.6f} ${strings.jaro_winkler_similarity(w, w2):.6f}')
		}
	}
	println(strings.get_close_matches('appel', ['ape', 'apple', 'peach', 'puppy', 'appel', 'apply'], 60))
	println(strings.get_close_matches('x', ['a', 'b'], 0))
	println(strings.levenshtein_pairs(['kitten', 'sitting', 'mitten', ''])!)
	println(strings.levenshtein_pairs(['one'])!)
	mut tw := strings.TabWriter{}
	tw.write_row(['name', 'size', 'kind'])
	tw.write_row(['héllo.v', '12'])
	tw.write_row(['a', '123456', 'file', 'extra'])
	println(tw.render() + '|')
	tw.min_width = 8
	tw.padding = 3
	println(tw.render() + '|')
	tw.reset()
	println(tw.render() + '|')
	mut sb := strings.new_builder(8)
	sb.write_u_decimal(0)
	sb.write_u_decimal(18446744073709551615)
	sb.write_repeated_rune(`é`, 3)
	sb.write_repeated_rune(`x`, 2)
	sb.write_repeated_rune(`y`, 0)
	println(sb.str())
	mut small := strings.new_builder(4)
	println(small.try_write_string('abc'))
	println(small.try_write_string('defgh'))
	println(small.try_write('d'.bytes()))
	println(small.try_write([]u8{}))
	println(small.str())
	mut g := strings.new_builder(2)
	g.write_string('ab')
	g.grow_len(3)
	println(g.len)
	mut s1 := strings.new_builder(4)
	mut s2 := strings.new_builder(4)
	s1.write_string('one')
	s2.write_string('two!')
	s1.swap(mut s2)
	println('${s1.str()} ${s2.str()}')
	mut t1 := strings.new_builder(4)
	mut t2 := strings.new_builder(4)
	t1.write_string('first')
	t1.transfer_to(mut t2)
	t1.write_string('second')
	t1.transfer_to(mut t2)
	println('${t1.len} ${t2.str()}')
	inputs := ['User{name:"John" settings:{theme:"dark"}}', 'a{}b', '  x{\n   y{z}\n}', "s{'}{'}", 'f{"a\\"}"}']
	for inp in inputs {
		mut ib := strings.new_builder(64)
		ib.indent(inp, indent_count: 2)
		println(ib.str())
		mut ib2 := strings.new_builder(64)
		ib2.indent(inp, block_start: `(`, block_end: `)`, indent_char: `\t`, indent_count: 1, starting_level: 1)
		println(ib2.str())
	}
}

// { dg-do run }
// { dg-output-file "strings-api-1.out" }
