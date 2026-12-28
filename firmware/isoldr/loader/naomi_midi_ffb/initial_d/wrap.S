/**
 * DreamShell ISO Loader
 * Initial D MIDI force-feedback hooks
 * (c)2026 SWAT <http://www.dc-swat.ru>
 */

	.little
	.text
	.align 2
	.global	_naomi_midi_ffb_id_game_jvs_stub
	.global	_naomi_midi_ffb_id_game_midi_stub
	.global	_naomi_midi_ffb_id_test_send_stub
	.global	_naomi_midi_ffb_id_test_midi_stub

_naomi_midi_ffb_id_game_jvs_stub:
	mov.l	r5, @-r15
	mov.l	r6, @-r15
	mov.l	r10, @-r15
	mov.l	r12, @-r15
	mov.l	r13, @-r15
	sts.l	macl, @-r15
	sts.l	pr, @-r15
	mov.l	mask_ptr, r0
	jsr	@r0
	nop
	mov.l	ready_ptr, r0
	jsr	@r0
	nop
	tst	r0, r0
	bf	id_game_ffb
	lds.l	@r15+, pr
	lds.l	@r15+, macl
	mov.l	@r15+, r13
	mov.l	@r15+, r12
	mov.l	@r15+, r10
	mov.l	@r15+, r6
	mov.l	@r15+, r5
	sts.l	pr, @-r15
	mov	r12, r3
	mov.b	@r3+, r1
	sts	macl, r0
	add	r5, r0
	mov.b	r1, @(r0, r10)
	sts	macl, r0
	mov.b	@r3, r1
	add	#1, r0
	add	r5, r0
	mov.b	r1, @(r0, r10)
	mov	r12, r1
	sts	macl, r0
	add	#2, r1
	add	#2, r0
	mov.b	@r1, r1
	add	r5, r0
	mov.b	r1, @(r0, r10)
	add	#3, r5
	mov.l	builder_var, r0
	mov.l	@r0, r0
	jsr	@r0
	nop
	mov	r13, r0
	mov.l	r5, @(r0, r6)
	lds.l	@r15+, pr
	rts
	nop
id_game_ffb:
	mov.l	next_wire_ptr, r0
	jsr	@r0
	nop
	lds.l	@r15+, pr
	lds.l	@r15+, macl
	mov.l	@r15+, r13
	mov.l	@r15+, r12
	mov.l	@r15+, r10
	mov.l	@r15+, r6
	mov.l	@r15+, r5
	sts.l	pr, @-r15
	sts	macl, r0
	add	r5, r0
	mov	r10, r1
	add	r0, r1
	mov.b	@r12, r0
	mov.b	r0, @r1
	mov	#3, r0
	mov	r1, r2
	add	#1, r2
	mov.b	r0, @r2
	mov	r12, r0
	add	#2, r0
	mov.b	@r0, r0
	mov	r1, r2
	add	#2, r2
	mov.b	r0, @r2
	mov.l	r1, @-r15
	mov.l	r5, @-r15
	mov.l	r6, @-r15
	mov.l	r13, @-r15
	mov.l	wire1_ptr, r0
	jsr	@r0
	nop
	mov.l	@(12, r15), r1
	mov	r1, r2
	add	#3, r2
	mov.b	r0, @r2
	mov.l	wire2_ptr, r0
	jsr	@r0
	nop
	mov.l	@(12, r15), r1
	mov	r1, r2
	add	#4, r2
	mov.b	r0, @r2
	mov.l	@r15+, r13
	mov.l	@r15+, r6
	mov.l	@r15+, r5
	mov.l	@r15+, r1
	add	#5, r5
	mov.l	builder_var, r0
	mov.l	@r0, r0
	jsr	@r0
	nop
	mov	r13, r0
	mov.l	r5, @(r0, r6)
	lds.l	@r15+, pr
	rts
	nop

_naomi_midi_ffb_id_game_midi_stub:
	sts.l	pr, @-r15
	mov.l	r4, @-r15
	mov.l	xlat_ptr, r0
	jsr	@r0
	nop
	mov.l	@r15+, r4
	lds.l	@r15+, pr
	mov.l	r8, @-r15
	mov.l	game_midi_state, r2
	mov	#1, r1
	mov	#0, r3
	mov.l	r14, @-r15
	mov	#2, r7
	mov.l	game_resume_midi, r0
	jmp	@r0
	nop

_naomi_midi_ffb_id_test_midi_stub:
	sts.l	pr, @-r15
	mov.l	r4, @-r15
	mov.l	xlat_ptr, r0
	jsr	@r0
	nop
	mov.l	@r15+, r4
	lds.l	@r15+, pr
	mov.l	r8, @-r15
	mov.l	test_midi_state, r2
	mov	#1, r1
	mov	#0, r3
	mov.l	r14, @-r15
	mov	#2, r7
	mov.l	test_resume_midi, r0
	jmp	@r0
	nop

_naomi_midi_ffb_id_test_send_stub:
	sts.l	pr, @-r15
	mov.l	r4, @-r15
	mov.l	r5, @-r15
	mov.l	r6, @-r15
	mov.l	send_ptr, r0
	jsr	@r0
	nop
	mov	r0, r1
	mov.l	@r15+, r6
	mov.l	@r15+, r5
	mov.l	@r15+, r4
	lds.l	@r15+, pr
	mov	r1, r5
	mov.l	r14, @-r15
	mov	r15, r14
	mov	#64, r1
	mul.l	r1, r4
	sts	macl, r2
	mov.l	send_buf, r1
	mov.l	resume_send, r0
	jmp	@r0
	nop

	.align 2
xlat_ptr:
	.long	_midi_xlat
send_ptr:
	.long	_ffb_send
game_midi_state:
	.long	0x0caa9760
game_resume_midi:
	.long	0x0c15ac8c
test_midi_state:
	.long	0x0c428308
test_resume_midi:
	.long	0x0c02f42c
send_buf:
	.long	0x0c40b620
resume_send:
	.long	0x0c0533cc
mask_ptr:
	.long	_ffb_mask_motor
ready_ptr:
	.long	_ffb_is_ready
next_wire_ptr:
	.long	_ffb_next_wire
wire1_ptr:
	.long	_ffb_wire1
wire2_ptr:
	.long	_ffb_wire2
builder_var:
	.long	_naomi_midi_id_builder
