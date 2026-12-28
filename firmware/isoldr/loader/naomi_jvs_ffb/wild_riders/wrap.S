	.little
	.text
	.align 2
	.global	_naomi_jvs_ffb_riders_stub

_naomi_jvs_ffb_riders_stub:
	sts.l	pr, @-r15
	mov.l	r5, @-r15
	mov.l	r7, @-r15
	mov.l	riders_map, r0
	jsr	@r0
	nop
	mov.l	@r15+, r7
	mov.l	@r15+, r5
	lds.l	@r15+, pr
	mov	r5, r4
	mov.l	riders_dip, r5
	mov	#15, r3
	mov.w	@(2, r13), r0
	mov.b	@r5, r5
	mov	#28, r2
	mov.l	riders_resume, r1
	jmp	@r1
	nop

	.align 2
riders_map:
	.long	_naomi_jvs_ffb_riders_map
riders_dip:
	.long	0x0cb74595
riders_resume:
	.long	0x0c15e18a
