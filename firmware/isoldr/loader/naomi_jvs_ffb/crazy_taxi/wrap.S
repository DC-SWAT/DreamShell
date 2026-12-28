	.little
	.text
	.align 2
	.global	_naomi_jvs_ffb_taxi_game_stub
	.global	_naomi_jvs_ffb_taxi_test_stub
	.global	_naomi_jvs_ffb_send_stub

_naomi_jvs_ffb_taxi_game_stub:
	sts.l	pr, @-r15
	mov.l	taxi_game_map, r0
	jsr	@r0
	nop
	lds.l	@r15+, pr
	add	#8, r15
	lds.l	@r15+, macl
	lds.l	@r15+, pr
	mov.l	@r15+, r8
	mov.l	@r15+, r9
	mov.l	@r15+, r10
	mov.l	@r15+, r11
	mov.l	@r15+, r13
	rts
	mov.l	@r15+, r14

_naomi_jvs_ffb_taxi_test_stub:
	sts.l	pr, @-r15
	mov.l	taxi_test_map, r0
	jsr	@r0
	nop
	lds.l	@r15+, pr
	add	#12, r15
	lds.l	@r15+, macl
	lds.l	@r15+, pr
	mov.l	@r15+, r8
	mov.l	@r15+, r9
	mov.l	@r15+, r10
	mov.l	@r15+, r12
	mov.l	@r15+, r13
	rts
	mov.l	@r15+, r14

_naomi_jvs_ffb_send_stub:
	sts.l	pr, @-r15
	mov.l	r4, @-r15
	mov.l	r5, @-r15
	mov	r6, r4
	mov.l	prepare, r0
	jsr	@r0
	mov	r7, r5
	mov.l	@r15+, r5
	mov.l	@r15+, r4
	mov.l	out_pkt, r0
	mov.l	@r0, r7
	mov.l	out_len, r0
	mov.l	@r0, r6
	lds.l	@r15+, pr
	mov.l	orig_send, r0
	mov.l	@r0, r0
	jmp	@r0
	nop

	.align 2
taxi_game_map:
	.long	_naomi_jvs_ffb_taxi_game_map
taxi_test_map:
	.long	_naomi_jvs_ffb_taxi_test_map
prepare:
	.long	_naomi_jvs_ffb_prepare
out_pkt:
	.long	_naomi_jvs_ffb_out_pkt
out_len:
	.long	_naomi_jvs_ffb_out_len
orig_send:
	.long	_naomi_jvs_ffb_orig_send
