	.little
	.text
	.align 2
	.global	_naomi_jvs_ffb_safari_game_stub
	.global	_naomi_jvs_ffb_safari_test_stub
	.global	_naomi_jvs_ffb_safari_game_ffb_stub
	.global	_naomi_jvs_ffb_safari_game_lamp_stub
	.global	_naomi_jvs_ffb_safari_test_ffb_stub
	.global	_naomi_jvs_ffb_safari_test_lamp_stub

_naomi_jvs_ffb_safari_game_stub:
	sts.l	pr, @-r15
	mov.l	safari_game_map, r0
	jsr	@r0
	nop
	lds.l	@r15+, pr
	add	#24, r15
	mov.b	@r9, r2
	lds.l	@r15+, macl
	mov.l	safari_flag, r3
	lds.l	@r15+, pr
	mov.b	r2, @r3
	mov.b	r14, @r9
	mov.l	@r15+, r8
	mov.l	@r15+, r9
	mov.l	@r15+, r10
	mov.l	@r15+, r11
	mov.l	@r15+, r12
	mov.l	@r15+, r13
	rts
	mov.l	@r15+, r14

_naomi_jvs_ffb_safari_test_stub:
	sts.l	pr, @-r15
	mov.l	safari_test_map, r0
	jsr	@r0
	nop
	lds.l	@r15+, pr
	add	#16, r15
	mov.b	r14, @r8
	lds.l	@r15+, macl
	lds.l	@r15+, pr
	mov.l	@r15+, r8
	mov.l	@r15+, r9
	mov.l	@r15+, r10
	mov.l	@r15+, r11
	mov.l	@r15+, r12
	mov.l	@r15+, r13
	rts
	mov.l	@r15+, r14

_naomi_jvs_ffb_safari_game_ffb_stub:
	sts.l	pr, @-r15
	mov.l	r13, @-r15
	mov.l	r14, @-r15
	mov	r6, r4
	mov.l	safari_out, r0
	jsr	@r0
	mov	r13, r5
	mov	r0, r6
	mov.l	@r15+, r14
	mov.l	@r15+, r13
	mov	r13, r7
	mov	#1, r5
	mov.l	safari_game_send, r0
	jsr	@r0
	mov	r5, r4
	mov.l	safari_game_dx, r3
	mov.b	r14, @r3
	lds.l	@r15+, pr
	mov.l	safari_game_epi, r0
	jmp	@r0
	nop

_naomi_jvs_ffb_safari_game_lamp_stub:
	sts.l	pr, @-r15
	mov.l	r13, @-r15
	mov.l	r14, @-r15
	mov	r0, r5
	mov.l	safari_lamp, r0
	jsr	@r0
	mov	r13, r4
	mov.l	@r15+, r14
	mov.l	@r15+, r13
	mov	r13, r7
	mov	#5, r6
	mov	#1, r5
	mov.l	safari_game_send, r0
	jsr	@r0
	mov	r5, r4
	lds.l	@r15+, pr
	mov.l	safari_game_epi, r0
	jmp	@r0
	nop

_naomi_jvs_ffb_safari_test_ffb_stub:
	sts.l	pr, @-r15
	mov.l	r13, @-r15
	mov.l	r14, @-r15
	mov	r6, r4
	mov.l	safari_out, r0
	jsr	@r0
	mov	r13, r5
	mov	r0, r6
	mov.l	@r15+, r14
	mov.l	@r15+, r13
	mov	r13, r7
	mov	#1, r5
	mov.l	safari_test_send, r0
	jsr	@r0
	mov	r5, r4
	mov.l	safari_test_dx, r3
	mov.b	r14, @r3
	lds.l	@r15+, pr
	mov.l	safari_test_epi, r0
	jmp	@r0
	nop

_naomi_jvs_ffb_safari_test_lamp_stub:
	sts.l	pr, @-r15
	mov.l	r13, @-r15
	mov.l	r14, @-r15
	mov	r0, r5
	mov.l	safari_lamp, r0
	jsr	@r0
	mov	r13, r4
	mov.l	@r15+, r14
	mov.l	@r15+, r13
	mov	r13, r7
	mov	#5, r6
	mov	#1, r5
	mov.l	safari_test_send, r0
	jsr	@r0
	mov	r5, r4
	lds.l	@r15+, pr
	mov.l	safari_test_epi, r0
	jmp	@r0
	nop

	.align 2
safari_game_map:
	.long	_naomi_jvs_ffb_safari_game_map
safari_test_map:
	.long	_naomi_jvs_ffb_safari_test_map
safari_flag:
	.long	0x0c2aad1d
safari_out:
	.long	_naomi_jvs_ffb_safari_out
safari_lamp:
	.long	_naomi_jvs_ffb_safari_lamp
safari_game_send:
	.long	0x0c0e7f54
safari_test_send:
	.long	0x0c027558
safari_game_dx:
	.long	0x0c16c139
safari_test_dx:
	.long	0x0c04e939
safari_game_epi:
	.long	0x0c0214fc
safari_test_epi:
	.long	0x0c020b26
