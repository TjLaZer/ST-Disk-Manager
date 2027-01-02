| 32-bit multiply and divide for the plain 68000 - by TjLaZer 2026
	.text
	.globl	__mulsi3,___mulsi3,__udivsi3,___udivsi3,__umodsi3,___umodsi3,__divsi3,___divsi3,__modsi3,___modsi3
__mulsi3:
___mulsi3:
	move.w	4(sp),d0	| high a * low b
	mulu.w	10(sp),d0
	move.w	6(sp),d1	| low a * high b
	mulu.w	8(sp),d1
	add.w	d1,d0
	swap	d0
	clr.w	d0
	move.w	6(sp),d1
	mulu.w	10(sp),d1
	add.l	d1,d0
	rts
| d0 / d1 -> d0 quotient, d1 remainder; keeps the rest
udm:	move.l	d2,-(sp)
	cmp.l	#0xffff,d1
	bhi.s	2f
	move.l	d0,d2		| divisor fits in 16 bits
	clr.w	d2
	swap	d2
	divu.w	d1,d2		| high part
	move.l	d3,-(sp)
	move.w	d2,d3
	move.w	d0,d2		| remainder:low
	divu.w	d1,d2
	move.w	d3,d0
	swap	d0
	move.w	d2,d0
	clr.w	d2
	swap	d2
	move.l	d2,d1
	move.l	(sp)+,d3
	move.l	(sp)+,d2
	rts
2:	movem.l	d3-d4,-(sp)
	moveq	#0,d2		| remainder
	moveq	#31,d3
3:	add.l	d0,d0
	addx.l	d2,d2
	cmp.l	d1,d2
	bcs.s	4f
	sub.l	d1,d2
	addq.l	#1,d0
4:	dbra	d3,3b
	move.l	d2,d1
	movem.l	(sp)+,d3-d4
	move.l	(sp)+,d2
	rts
__udivsi3:
___udivsi3:
	move.l	4(sp),d0
	move.l	8(sp),d1
	bra.s	udm
__umodsi3:
___umodsi3:
	move.l	4(sp),d0
	move.l	8(sp),d1
	bsr	udm
	move.l	d1,d0
	rts
__divsi3:
___divsi3:
	move.l	4(sp),d0
	move.l	8(sp),d1
	move.l	d2,-(sp)
	move.l	d0,d2
	eor.l	d1,d2
	tst.l	d0
	bpl.s	1f
	neg.l	d0
1:	tst.l	d1
	bpl.s	2f
	neg.l	d1
2:	bsr	udm
	tst.l	d2
	bpl.s	3f
	neg.l	d0
3:	move.l	(sp)+,d2
	rts
__modsi3:
___modsi3:
	move.l	4(sp),d0
	move.l	8(sp),d1
	move.l	d2,-(sp)
	move.l	d0,d2
	bpl.s	1f
	neg.l	d0
1:	tst.l	d1
	bpl.s	2f
	neg.l	d1
2:	bsr	udm
	move.l	d1,d0
	tst.l	d2
	bpl.s	3f
	neg.l	d0
3:	move.l	(sp)+,d2
	rts
