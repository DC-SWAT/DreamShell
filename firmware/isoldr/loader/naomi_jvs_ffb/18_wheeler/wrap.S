	.little
	.text
	.align 2
	.global	_naomi_jvs_ffb_wheeler_game_stub
	.global	_naomi_jvs_ffb_wheeler_test_stub

_naomi_jvs_ffb_wheeler_game_stub:
	sts.l	pr, @-r15
	mov.l	wheeler_game_map, r0
	jsr	@r0
	nop
	lds.l	@r15+, pr
	lds.l	@r15+, pr
	mov.l	@r15+, r8
	mov.l	@r15+, r9
	mov.l	@r15+, r10
	mov.l	@r15+, r11
	mov.l	@r15+, r12
	mov.l	@r15+, r13
	rts
	mov.l	@r15+, r14

_naomi_jvs_ffb_wheeler_test_stub:
	sts.l	pr, @-r15
	mov.l	wheeler_test_map, r0
	jsr	@r0
	nop
	lds.l	@r15+, pr
	add	#8, r15
	lds.l	@r15+, macl
	mov.l	@r15+, r8
	mov.l	@r15+, r9
	mov.l	@r15+, r10
	mov.l	@r15+, r11
	mov.l	@r15+, r12
	rts
	mov.l	@r15+, r13

	.align 2
wheeler_game_map:
	.long	_naomi_jvs_ffb_wheeler_game_map
wheeler_test_map:
	.long	_naomi_jvs_ffb_wheeler_test_map
