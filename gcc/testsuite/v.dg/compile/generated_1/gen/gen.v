@[generated]
module gen

pub const _zbr_Scale = 10

pub struct _zbr_ty_Vec {
pub:
	xPos int
}

pub fn _zbr_ty_Vec.make(xPos int) _zbr_ty_Vec {
	return _zbr_ty_Vec{
		xPos: xPos
	}
}

pub fn (v _zbr_ty_Vec) scaled() int {
	return v.xPos * _zbr_Scale
}

pub enum _zbr_ty_Mode {
	slowMode
	fastMode
}

pub type _zbr_ty_Value = _zbr_ty_Vec | _zbr_ty_Mode | int
