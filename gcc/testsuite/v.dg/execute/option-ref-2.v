// As with the official compiler: `*b?` of a reference B to an option is
// `(*b)?`, also as the target of an assignment; a reference to an option
// compares the option with none; `x?` and `x or {}` of an option that
// `x != none` narrows give its value; the indirections of an option are
// its payload's, and an optional reference is nil when it is none.
struct Tag {
	id     string
	parent ?&Tag
}

fn is_nil[T](val T) bool {
	$if T.indirections != 0 {
		return val == unsafe { nil }
	}
	return false
}

fn main() {
	mut opt := ?int(1)
	ref_opt := &opt
	println(*ref_opt? + 1)
	unsafe {
		*ref_opt? = 2
	}
	println(opt)
	none_opt := ?int(none)
	println(&none_opt == none)
	println(ref_opt == none)
	t := Tag{
		parent: &Tag{
			id: 'p'
		}
	}
	if t.parent != none {
		println(t.parent?.id)
		p := t.parent or { panic('no parent') }
		println(p.id)
	}
	println(is_nil(Tag{}.parent))
	println(is_nil(t.parent))
}

// { dg-do run }
// { dg-output-file "option-ref-2.out" }
