// Copyright (C) 2026 Free Software Foundation, Inc.
// This file is part of the GNU V run-time library (libv), under the GPLv3
// with the GCC Runtime Library Exception, version 3.1.
module sync

fn C.__v_chan_new(esize int, cap int) voidptr
fn C.__v_chan_push(ch voidptr, elem voidptr) i32
fn C.__v_chan_pop(ch voidptr, out voidptr) i32
fn C.__v_chan_try_push(ch voidptr, elem voidptr) i32
fn C.__v_chan_try_pop(ch voidptr, out voidptr) i32
fn C.__v_chan_close(ch voidptr)
fn C.__v_chan_len(ch voidptr) int
fn C.__v_chan_closed(ch voidptr) bool
fn C.__v_chan_select_mode(n int, chans voidptr, is_push voidptr, ptrs voidptr, timeout_ns i64, mode i32) int

// Direction says whether channel_select pushes to a channel or pops from
// it.
pub enum Direction {
	pop
	push
}

// Channel is a channel that knows its elements only by their size; its
// methods take the addresses of the values they push and pop.
pub struct Channel {
	h       voidptr
	objsize u32
pub:
	cap u32 // the number of values the channel can hold
}

// new_channel returns a channel of values of type T that holds up to `n`
// values; with `n` 0, pushes wait for a receiver.
pub fn new_channel[T](n u32) &Channel {
	size := if sizeof(T) > 0 { u32(sizeof(T)) } else { u32(1) }
	return &Channel{
		h:       C.__v_chan_new(int(size), int(n))
		objsize: size
		cap:     n
	}
}

// close closes the channel: pushes fail from then on, and pops succeed
// until the values it holds are taken.
pub fn (mut ch Channel) close(errs ...IError) {
	C.__v_chan_close(ch.h)
}

// len returns the number of values in the channel.
pub fn (mut ch Channel) len() int {
	return C.__v_chan_len(ch.h)
}

// closed reports whether the channel is closed.
pub fn (mut ch Channel) closed() bool {
	return C.__v_chan_closed(ch.h)
}

// push pushes the value at `src`, waiting for room; it panics if the
// channel is closed.
@[unsafe: gvc]
pub fn (mut ch Channel) push(src voidptr) {
	if C.__v_chan_push(ch.h, src) == 2 {
		panic('push on closed channel')
	}
}

// try_push pushes the value at `src` if that needs no waiting.
@[unsafe: gvc]
pub fn (mut ch Channel) try_push(src voidptr) ChanState {
	return chan_state(C.__v_chan_try_push(ch.h, src))
}

// pop pops a value into `dest`, waiting for one.  It returns false when
// the channel is closed and empty.
@[unsafe: gvc]
pub fn (mut ch Channel) pop(dest voidptr) bool {
	return C.__v_chan_pop(ch.h, dest) == 0
}

// try_pop pops a value into `dest` if one is there.
@[unsafe: gvc]
pub fn (mut ch Channel) try_pop(dest voidptr) ChanState {
	return chan_state(C.__v_chan_try_pop(ch.h, dest))
}

fn chan_state(r i32) ChanState {
	return match r {
		0 { .success }
		1 { .not_ready }
		else { .closed }
	}
}

// channel_select waits until one of the channels can push (`dir[i] ==
// .push`) the value at `objrefs[i]`, or pop (`.pop`) a value into it, and
// does that.  It returns the index of the channel, -1 when `timeout`
// nanoseconds pass first, and -2 when all channels are closed.  With
// `timeout` max_i64 it waits without a time limit, and with 0 or less it
// does not wait; a negative `timeout` also counts closed channels as
// closed even when they hold values.
@[unsafe: gvc]
pub fn channel_select(mut channels []&Channel, dir []Direction, mut objrefs []voidptr, timeout i64) int {
	n := channels.len
	if dir.len != n || objrefs.len != n {
		panic('sync.channel_select: the arrays have different lengths')
	}
	mut handles := []voidptr{len: n}
	mut push := []i32{len: n}
	for i in 0 .. n {
		handles[i] = channels[i].h
		if dir[i] == .push {
			push[i] = 1
		}
	}
	return unsafe {
		C.__v_chan_select_mode(n, handles.data, push.data, objrefs.data, timeout, 0)
	}
}
