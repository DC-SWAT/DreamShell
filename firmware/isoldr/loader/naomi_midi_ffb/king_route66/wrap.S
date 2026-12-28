/**
 * DreamShell ISO Loader
 * King of Route 66 MIDI force-feedback hooks
 * (c)2026 SWAT <http://www.dc-swat.ru>
 */

	.little
	.text
	.align 2
	.global	_naomi_midi_ffb_kr_jvs_stub
	.global	_naomi_midi_ffb_kr_midi_stub

_naomi_midi_ffb_kr_jvs_stub:
	sts.l	pr, @-r15
	mov.l	r4, @-r15
	mov.l	r5, @-r15
	mov.l	r6, @-r15
	mov	r6, r0
	tst	r0, r0
	bt	kr_jvs_skip
	mov.l	apply_ptr, r0
	jsr	@r0
	nop
	mov	r0, r5
	bra	kr_jvs_done
	nop
kr_jvs_skip:
	mov.l	@r15, r6
	mov.l	@(4, r15), r5
kr_jvs_done:
	mov.l	@r15+, r6
	add	#4, r15
	mov.l	@r15+, r4
	lds.l	@r15+, pr
	mov.l	r14, @-r15
	mov	r15, r14
	mov	#64, r1
	mul.l	r1, r4
	sts	macl, r2
	mov.l	jvs_lit, r1
	mov.l	resume_jvs, r0
	jmp	@r0
	nop

_naomi_midi_ffb_kr_midi_stub:
	sts.l	pr, @-r15
	mov.l	r4, @-r15
	mov.l	r5, @-r15
	mov.l	r6, @-r15
	add	#-4, r15
	mov	r4, r0
	mov.b	r0, @r15
	mov	r5, r0
	mov	r15, r1
	add	#1, r1
	mov.b	r0, @r1
	mov	r6, r0
	add	#1, r1
	mov.b	r0, @r1
	mov.l	xlat_ptr, r0
	jsr	@r0
	mov	r15, r4
	mov.l	reply_ptr, r0
	jsr	@r0
	nop
	add	#4, r15
	mov.l	@r15+, r6
	mov.l	@r15+, r5
	mov.l	@r15+, r4
	lds.l	@r15+, pr
	mov.l	r8, @-r15
	mov.l	midi_lit, r1
	mov.l	r9, @-r15
	extu.b	r4, r0
	mov.l	r10, @-r15
	extu.b	r5, r7
	mov.l	resume_midi, r0
	jmp	@r0
	nop

	.align 2
apply_ptr:
	.long	_naomi_midi_kr_apply
xlat_ptr:
	.long	_midi_xlat
reply_ptr:
	.long	_naomi_midi_kr_reply
resume_jvs:
	.long	0x0c1172ec
resume_midi:
	.long	0x0c0237ac
jvs_lit:
	.long	0x0c374290
midi_lit:
	.long	0x0c19713b
