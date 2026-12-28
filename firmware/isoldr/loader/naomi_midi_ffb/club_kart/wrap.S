/**
 * DreamShell ISO Loader
 * Club Kart MIDI force-feedback hooks
 * (c)2026 SWAT <http://www.dc-swat.ru>
 */

	.little
	.text
	.align 2
	.global	_naomi_midi_ffb_ck_game_jvs_stub
	.global	_naomi_midi_ffb_ck_game_midi_stub
	.global	_naomi_midi_ffb_ck_test_jvs_stub
	.global	_naomi_midi_ffb_ck_test_midi_stub

_naomi_midi_ffb_ck_game_jvs_stub:
	sts.l	pr, @-r15
	mov.l	r4, @-r15
	mov.l	apply_ptr, r0
	jsr	@r0
	nop
	mov.l	@r15+, r4
	lds.l	@r15+, pr
	mov.w	game_stride_lit, r1
	mov	r4, r5
	sts.l	macl, @-r15
	mov	#7, r3
	mov.w	game_bits_lit, r0
	mul.l	r1, r4
	mov.l	game_resume_jvs, r0
	jmp	@r0
	nop
	.align 2
game_stride_lit:
	.word	0x00ac
game_bits_lit:
	.word	0x00a0

_naomi_midi_ffb_ck_game_midi_stub:
	sts.l	pr, @-r15
	mov.l	r4, @-r15
	mov.l	r5, @-r15
	mov	r5, r4
	mov.l	xlat_ptr, r0
	jsr	@r0
	nop
	mov.l	@r15+, r5
	mov.l	@r15+, r4
	lds.l	@r15+, pr
	mov	r4, r6
	mov	#64, r2
	add	#64, r6
	sts.l	pr, @-r15
	mov.l	@(28, r6), r1
	mov.l	@(16, r6), r7
	mov.l	game_resume_midi, r0
	jmp	@r0
	nop

_naomi_midi_ffb_ck_test_jvs_stub:
	sts.l	pr, @-r15
	mov.l	r4, @-r15
	mov.l	apply_ptr, r0
	jsr	@r0
	nop
	mov.l	@r15+, r4
	lds.l	@r15+, pr
	mov.w	test_stride_lit, r1
	mov	r4, r5
	sts.l	macl, @-r15
	mov	#7, r3
	mov.w	test_bits_lit, r0
	mul.l	r1, r4
	mov.l	test_resume_jvs, r0
	jmp	@r0
	nop
	.align 2
test_stride_lit:
	.word	0x00ac
test_bits_lit:
	.word	0x00a0

_naomi_midi_ffb_ck_test_midi_stub:
	sts.l	pr, @-r15
	mov.l	r4, @-r15
	mov.l	r5, @-r15
	mov	r5, r4
	mov.l	xlat_ptr, r0
	jsr	@r0
	nop
	mov.l	@r15+, r5
	mov.l	@r15+, r4
	lds.l	@r15+, pr
	mov	r4, r6
	mov	#64, r2
	add	#64, r6
	sts.l	pr, @-r15
	mov.l	@(28, r6), r1
	mov.l	@(16, r6), r7
	mov.l	test_resume_midi, r0
	jmp	@r0
	nop

	.align 2
apply_ptr:
	.long	_naomi_midi_ck_apply
xlat_ptr:
	.long	_midi_xlat
game_resume_jvs:
	.long	0x0c09a80c
game_resume_midi:
	.long	0x0c09224c
test_resume_jvs:
	.long	0x0c03872c
test_resume_midi:
	.long	0x0c0330ec
