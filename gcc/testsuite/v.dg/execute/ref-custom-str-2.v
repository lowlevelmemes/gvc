// { dg-do run }
// { dg-output-file "ref-custom-str-2.out" }

type CustomLabel = int
type CustomLabelPointer = &CustomLabel
type RefCustomLabel = int
type RefCustomLabelPointer = &RefCustomLabel
type CustomIntPointer = &int
type WrappedCustomIntPointer = CustomIntPointer

fn (label CustomLabel) str() string {
	return 'Label(${int(label)})'
}

fn (label &RefCustomLabel) str() string {
	return 'RefLabel(${int(*label)})'
}

fn (p CustomIntPointer) str() string {
	return 'IntPointer'
}

fn main() {
	label := CustomLabel(7)
	println('${&label}')
	println(&label)
	p := CustomLabelPointer(&label)
	println('${p}')
	println(p)
	rl := RefCustomLabel(8)
	println('${&rl}')
	println((&rl).str())
	println(&rl)
	rp := RefCustomLabelPointer(&rl)
	println('${rp}')
	println(rp.str())
	println(rp)
	i := 9
	cp := CustomIntPointer(&i)
	println('${cp}')
	println(cp)
	wp := WrappedCustomIntPointer(&i)
	println('${wp}')
	println(wp)
	println(rl)
	println('${rl}')
}
