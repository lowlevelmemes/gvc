// As with the official compiler, an alias of a reference to a struct has
// the fields of the struct for the interfaces that it implements, which
// read as zero through a nil reference.
interface HasValue {
	value int
	name() string
}

struct ValueRecord {
	value int
}

fn (r ValueRecord) name() string {
	return 'underlying record'
}

type ValueRecordPtr = &ValueRecord

fn optional_value(value ?HasValue) int {
	return (value or { return -1 }).value
}

fn show(h HasValue) string {
	return '${h.name()} ${h.value}'
}

fn main() {
	missing := ValueRecordPtr(unsafe { nil })
	println(optional_value(missing))
	println(optional_value(ValueRecordPtr(&ValueRecord{ value: 42 })))
	println(show(ValueRecordPtr(&ValueRecord{ value: 7 })))
}

// { dg-output-file "iface-ptr-alias-field-1.out" }
