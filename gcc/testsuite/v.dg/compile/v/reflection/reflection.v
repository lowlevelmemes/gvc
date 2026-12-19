// The declarations that the tables of the official module v.reflection are
// made of.
module reflection

__global g_modules []Module

pub enum VLanguage {
	v
	c
}

type VType = u64

pub enum VKind {
	void
	voidptr
	byteptr
	charptr
	i8
	i16
	i32
	i64
	int
	isize
	u8
	u16
	u32
	u64
	uint
	f32
	f64
	char
	rune
	bool
	string
	array
	map
	struct
	multi_return
	sum_type
	alias
	enum
	interface
}

pub struct Array {
	nr_dims   int
	elem_type int
}

pub struct Alias {
	parent_idx int
	language   VLanguage
}

pub struct Interface {
	name       string
	methods    []Function
	is_generic bool
}

pub struct None {}

pub struct Enum {
	vals    []string
	is_flag bool
}

pub struct StructField {
	name   string
	typ    VType
	attrs  []VAttribute
	is_pub bool
	is_mut bool
}

pub struct Struct {
	attrs  []VAttribute
	fields []StructField
}

pub struct SumType {
	variants []VType
}

pub struct Map {
	key_type   VType
	value_type VType
}

pub struct MultiReturn {
	types []VType
}

pub type TypeInfo = Alias
	| Array
	| Enum
	| Interface
	| Map
	| MultiReturn
	| None
	| Struct
	| SumType

pub struct TypeSymbol {
	name     string
	mod      string
	idx      int
	language VLanguage
	kind     VKind
	info     TypeInfo
	methods  []Function
}

pub struct Type {
	name string
	idx  int
}

pub struct Module {
pub:
	name string
}

pub struct FunctionArg {
	name   string
	typ    VType
	is_mut bool
}

pub struct Function {
	mod_name     string
	name         string
	attrs        []VAttribute
	args         []FunctionArg
	file_idx     int
	line_start   int
	line_end     int
	is_variadic  bool
	return_typ   VType
	receiver_typ VType
	is_pub       bool
}

pub fn get_modules() []Module {
	return g_modules
}

fn add_module(name string) {
	g_modules << Module{name}
}

fn add_func(func Function) {}

fn add_type(t Type) {}

fn add_type_symbol(s TypeSymbol) {}

fn add_string(str string, idx int) {}
