	.assume	adl=1

	.section	.text,"ax",@progbits
	.global	_asm_hline_dashed
	.global	_asm_vline_dashed
	.global	_asm_stipple_vspan
	.global	_asm_thick_vseg

;-----------------------------------------------------------------------
; Helper: compute HL = y * 320 (0 <= A = y < 240). Clobbers HL.
;-----------------------------------------------------------------------
.L_mul_y320:
	ld	h, a
	ld	l, 160
	mlt	hl			; HL = y * 160 (HLU = 0)
	add	hl, hl			; HL = y * 320 (24-bit)
	ret

;-----------------------------------------------------------------------
; void asm_hline_dashed(uint8_t *vbuf, int x1, int x2, int y, uint8_t color, uint8_t dash_mask)
; Args: ix+6=vbuf, ix+9=x1, ix+12=x2, ix+15=y, ix+18=color, ix+21=dash_mask
;-----------------------------------------------------------------------
_asm_hline_dashed:
	push	ix
	ld	ix, 0
	add	ix, sp

	; Check 0 <= y < 240
	ld	hl, (ix + 15)
	ld	de, 240
	or	a, a
	sbc	hl, de
	jr	nc, .L_hl_done		; unsigned >= 240 or < 0

	; Ensure x1 <= x2
	ld	hl, (ix + 9)		; x1
	ld	de, (ix + 12)		; x2
	or	a, a
	sbc	hl, de
	jr	c, .L_hl_ordered
	jr	z, .L_hl_ordered
	; swap x1, x2
	ld	hl, (ix + 12)
	ld	de, (ix + 9)
	ld	(ix + 9), hl
	ld	(ix + 12), de
.L_hl_ordered:
	; Clamp x1 >= 0
	ld	hl, (ix + 9)
	bit	7, (ix + 11)		; negative?
	jr	z, .L_hl_x1_ok
	ld	hl, 0
	ld	(ix + 9), hl
.L_hl_x1_ok:
	; Clamp x2 <= 319
	ld	hl, (ix + 12)
	bit	7, (ix + 14)
	jr	nz, .L_hl_done
	ld	de, 319
	or	a, a
	sbc	hl, de
	jr	c, .L_hl_x2_ok
	jr	z, .L_hl_x2_ok
	ld	(ix + 12), de
.L_hl_x2_ok:
	; Check count = x2 - x1 + 1 > 0
	ld	hl, (ix + 12)
	ld	de, (ix + 9)
	or	a, a
	sbc	hl, de
	jr	c, .L_hl_done
	inc	hl
	push	hl			; save count on stack

	; Compute ptr = vbuf + y*320 + x1
	ld	a, (ix + 15)
	call	.L_mul_y320
	ld	de, (ix + 6)		; vbuf
	add	hl, de
	ld	de, (ix + 9)		; x1
	add	hl, de

	pop	bc			; BC = pixel count
	ld	a, (ix + 9)		; x1 low byte
	and	a, 7
	ld	e, a			; bit index 0..7
	ld	d, (ix + 21)		; dash_mask
	; Build rotated mask so bit 0 corresponds to x1 & 7
	ld	a, d
	jr	z, .L_hl_mask_ready
.L_hl_rot:
	rrca
	dec	e
	jr	nz, .L_hl_rot
.L_hl_mask_ready:
	ld	d, a
	ld	e, (ix + 18)		; color
.L_hl_loop:
	rrc	d
	jr	nc, .L_hl_skip
	ld	(hl), e
.L_hl_skip:
	inc	hl
	dec	bc
	ld	a, b
	or	a, c
	jr	nz, .L_hl_loop

.L_hl_done:
	pop	ix
	ret

;-----------------------------------------------------------------------
; void asm_vline_dashed(uint8_t *vbuf, int x, int y1, int y2, uint8_t color, uint8_t dash_mask)
; Args: ix+6=vbuf, ix+9=x, ix+12=y1, ix+15=y2, ix+18=color, ix+21=dash_mask
;-----------------------------------------------------------------------
_asm_vline_dashed:
	push	ix
	ld	ix, 0
	add	ix, sp

	; Check 0 <= x < 320
	ld	hl, (ix + 9)
	ld	de, 320
	or	a, a
	sbc	hl, de
	jr	nc, .L_vl_done

	; Ensure y1 <= y2
	ld	hl, (ix + 12)
	ld	de, (ix + 15)
	or	a, a
	sbc	hl, de
	jr	c, .L_vl_ordered
	jr	z, .L_vl_ordered
	ld	hl, (ix + 15)
	ld	de, (ix + 12)
	ld	(ix + 12), hl
	ld	(ix + 15), de
.L_vl_ordered:
	; Clamp y1 >= 0
	bit	7, (ix + 14)
	jr	z, .L_vl_y1_ok
	ld	hl, 0
	ld	(ix + 12), hl
.L_vl_y1_ok:
	; Clamp y2 <= 239
	bit	7, (ix + 17)
	jr	nz, .L_vl_done
	ld	hl, (ix + 15)
	ld	de, 239
	or	a, a
	sbc	hl, de
	jr	c, .L_vl_y2_ok
	jr	z, .L_vl_y2_ok
	ld	(ix + 15), de
.L_vl_y2_ok:
	; count = y2 - y1 + 1
	ld	hl, (ix + 15)
	ld	de, (ix + 12)
	or	a, a
	sbc	hl, de
	jr	c, .L_vl_done
	inc	hl
	ld	b, l			; count <= 240 fits in B

	ld	a, (ix + 12)		; y1
	call	.L_mul_y320
	ld	de, (ix + 6)
	add	hl, de
	ld	de, (ix + 9)		; x
	add	hl, de

	ld	a, (ix + 12)
	and	a, 7
	ld	e, a
	ld	a, (ix + 21)		; dash_mask
	jr	z, .L_vl_mask_ready
.L_vl_rot:
	rrca
	dec	e
	jr	nz, .L_vl_rot
.L_vl_mask_ready:
	ld	c, a			; rotated mask
	ld	a, (ix + 18)		; color
	ld	de, 320
.L_vl_loop:
	rrc	c
	jr	nc, .L_vl_skip
	ld	(hl), a
.L_vl_skip:
	add	hl, de
	djnz	.L_vl_loop

.L_vl_done:
	pop	ix
	ret

;-----------------------------------------------------------------------
; void asm_stipple_vspan(uint8_t *vbuf, int x, int y1, int y2, uint8_t color)
; Args: ix+6=vbuf, ix+9=x, ix+12=y1, ix+15=y2, ix+18=color
; Draws where (x ^ y) & 1 == 0, stepping 2 rows (+640) per iteration.
;-----------------------------------------------------------------------
_asm_stipple_vspan:
	push	ix
	ld	ix, 0
	add	ix, sp

	; Bounds checks: 0 <= x < 320
	ld	hl, (ix + 9)
	ld	de, 320
	or	a, a
	sbc	hl, de
	jr	nc, .L_st_done

	; Clamp y1 >= 0, y2 <= 239
	bit	7, (ix + 14)
	jr	z, .L_st_y1_ok
	ld	hl, 0
	ld	(ix + 12), hl
.L_st_y1_ok:
	bit	7, (ix + 17)
	jr	nz, .L_st_done
	ld	hl, (ix + 15)
	ld	de, 239
	or	a, a
	sbc	hl, de
	jr	c, .L_st_y2_ok
	jr	z, .L_st_y2_ok
	ld	(ix + 15), de
.L_st_y2_ok:
	; Align y1 parity to (x & 1)
	ld	a, (ix + 12)
	ld	c, a
	ld	a, (ix + 9)
	xor	a, c
	and	a, 1
	jr	z, .L_st_aligned
	ld	hl, (ix + 12)
	inc	hl
	ld	(ix + 12), hl
.L_st_aligned:
	; Check y1 <= y2
	ld	hl, (ix + 15)
	ld	de, (ix + 12)
	or	a, a
	sbc	hl, de
	jr	c, .L_st_done
	; iterations = ((y2 - y1) >> 1) + 1
	srl	l
	inc	l
	ld	b, l

	ld	a, (ix + 12)
	call	.L_mul_y320
	ld	de, (ix + 6)
	add	hl, de
	ld	de, (ix + 9)
	add	hl, de

	ld	a, (ix + 18)		; color
	ld	de, 640
.L_st_loop:
	ld	(hl), a
	add	hl, de
	djnz	.L_st_loop

.L_st_done:
	pop	ix
	ret

;-----------------------------------------------------------------------
; void asm_thick_vseg(uint8_t *vbuf, int x, int y1, int y2, uint8_t color,
;                     int clip_x1, int clip_x2, int clip_y1, int clip_y2)
; Args: ix+6=vbuf, ix+9=x, ix+12=y1, ix+15=y2, ix+18=color,
;       ix+21=clip_x1, ix+24=clip_x2, ix+27=clip_y1, ix+30=clip_y2
;-----------------------------------------------------------------------
_asm_thick_vseg:
	push	ix
	ld	ix, 0
	add	ix, sp

	; Check x in [clip_x1, clip_x2]
	ld	hl, (ix + 9)
	ld	de, (ix + 21)		; clip_x1
	or	a, a
	sbc	hl, de
	jp	m, .L_tv_done		; x < clip_x1
	ld	hl, (ix + 24)		; clip_x2
	ld	de, (ix + 9)
	or	a, a
	sbc	hl, de
	jp	m, .L_tv_done		; x > clip_x2

	; Order y1 <= y2 (signed compare)
	ld	hl, (ix + 12)
	ld	de, (ix + 15)
	or	a, a
	sbc	hl, de
	jp	m, .L_tv_y_ordered
	jr	z, .L_tv_y_ordered
	ld	hl, (ix + 15)
	ld	de, (ix + 12)
	ld	(ix + 12), hl
	ld	(ix + 15), de
.L_tv_y_ordered:
	; Clamp y1 = max(y1, clip_y1)
	ld	hl, (ix + 12)
	ld	de, (ix + 27)
	or	a, a
	sbc	hl, de
	jp	p, .L_tv_y1_ok
	ld	(ix + 12), de
.L_tv_y1_ok:
	; Clamp y2 = min(y2, clip_y2)
	ld	hl, (ix + 30)
	ld	de, (ix + 15)
	or	a, a
	sbc	hl, de
	jp	p, .L_tv_y2_ok
	ld	hl, (ix + 30)
	ld	(ix + 15), hl
.L_tv_y2_ok:
	; Check count = y2 - y1 + 1 > 0
	ld	hl, (ix + 15)
	ld	de, (ix + 12)
	or	a, a
	sbc	hl, de
	jp	m, .L_tv_done
	inc	hl
	ld	b, l			; <= 240

	ld	a, (ix + 12)
	call	.L_mul_y320
	ld	de, (ix + 6)
	add	hl, de
	ld	de, (ix + 9)
	add	hl, de

	; Check if x + 1 <= clip_x2 (2px width)
	ld	de, (ix + 9)
	inc	de
	push	hl
	ld	hl, (ix + 24)		; clip_x2
	or	a, a
	sbc	hl, de
	pop	hl
	ld	a, (ix + 18)		; color
	ld	de, 320
	jp	m, .L_tv_loop_1px
.L_tv_loop_2px:
	ld	(hl), a
	inc	hl
	ld	(hl), a
	dec	hl
	add	hl, de
	djnz	.L_tv_loop_2px
	jr	.L_tv_done

.L_tv_loop_1px:
	ld	(hl), a
	add	hl, de
	djnz	.L_tv_loop_1px

.L_tv_done:
	pop	ix
	ret

	.section	.note.GNU-stack,"",@progbits
