	.little
	.text
	.align 2
	.global	_naomi_jvs_ffb_alien_stub
	.global	_naomi_jvs_ffb_alien_lamp_stub

_naomi_jvs_ffb_alien_stub:
	sts.l	pr, @-r15
	mov.l	alien_map, r0
	jsr	@r0
	nop
	lds.l	@r15+, pr
	add	#4, r15
	lds.l	@r15+, macl
	mov.l	@r15+, r8
	mov.l	@r15+, r9
	mov.l	@r15+, r10
	mov.l	@r15+, r11
	mov.l	@r15+, r13
	rts
	mov.l	@r15+, r14

_naomi_jvs_ffb_alien_lamp_stub:
	sts.l	pr, @-r15
	mov.l	alien_lamp, r0
	jsr	@r0
	nop
	lds.l	@r15+, pr
	rts
	nop

	.align 2
alien_map:
	.long	_naomi_jvs_ffb_alien_map
alien_lamp:
	.long	_naomi_jvs_ffb_alien_lamp
