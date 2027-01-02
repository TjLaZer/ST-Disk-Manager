| scaled and dithered picture lines - by TjLaZer 2026
| px0(const u8 *l, const u32 **t, u32 x, u32 step, int n, u32 *out)   x, step: 16.16; n: groups of 8 pixels
	.text
	.globl	px0,px1
	.macro	one0 a
	move.l	d1,d3
	swap	d3
	moveq	#0,d4
	move.b	(a0,d3.w),d4
	add.w	d4,d4
	add.w	d4,d4
	add.l	d0,d0
	or.l	(\a,d4.w),d0
	add.l	d2,d1
	.endm
px0:	movem.l	d2-d7/a2-a6,-(sp)
	move.l	48(sp),a0
	move.l	52(sp),a5
	movem.l	(a5),a1-a4
	move.l	56(sp),d1
	move.l	60(sp),d2
	move.l	64(sp),d7
	move.l	68(sp),a5
	subq.w	#1,d7
1:	moveq	#0,d0
	one0	a1
	one0	a2
	one0	a3
	one0	a4
	one0	a1
	one0	a2
	one0	a3
	one0	a4
	move.l	d0,(a5)+
	dbra	d7,1b
	movem.l	(sp)+,d2-d7/a2-a6
	rts
| px1(const u16 *c, const u8 *g[4], const u16 *h[4], const u32 *nt, u32 x, u32 step, int n, u32 *out)
	.macro	one1 g
	move.l	d1,d3
	swap	d3
	add.w	d3,d3
	move.w	(a0,d3.w),d4
	moveq	#0,d5
	move.b	d4,d5
	move.l	d6,a5
	move.l	\g*4(a5),a5
	move.b	(a5,d5.w),d5
	lsr.w	#8,d4
	add.w	d4,d4
	move.l	a6,a5
	move.l	\g*4(a5),a5
	or.w	(a5,d4.w),d5
	add.w	d5,d5
	add.w	d5,d5
	add.l	d0,d0
	or.l	(a1,d5.w),d0
	add.l	d2,d1
	.endm
px1:	movem.l	d2-d7/a2-a6,-(sp)
	move.l	48(sp),a0
	move.l	52(sp),d6
	move.l	56(sp),a6
	move.l	60(sp),a1
	move.l	64(sp),d1
	move.l	68(sp),d2
	move.l	72(sp),d7
	move.l	76(sp),a2
	subq.w	#1,d7
1:	moveq	#0,d0
	one1	0
	one1	1
	one1	2
	one1	3
	one1	0
	one1	1
	one1	2
	one1	3
	move.l	d0,(a2)+
	dbra	d7,1b
	movem.l	(sp)+,d2-d7/a2-a6
	rts
| void cflush(void): new code is in memory, empty the caches. Through superexec; cputype is 0, 10, 20 ...
	.globl	cflush,cputype
cflush:	move.l	cputype,d0
	cmp.l	#20,d0
	blt.s	2f
	cmp.l	#40,d0
	blt.s	1f
	.word	0xf4f8		| cpusha bc
	rts
1:	.word	0x4e7a,0x0002	| movec cacr,d0
	or.w	#0x0808,d0
	.word	0x4e7b,0x0002	| movec d0,cacr
2:	rts
	.bss
	.even
cputype:	.ds.l	1
	.text

| void unlz4(const u8 *src, u32 n, u8 *dst)
	.text
	.globl	unlz4
unlz4:	movem.l	d2-d4/a2-a3,-(sp)
	move.l	24(sp),a0
	move.l	28(sp),d0
	lea	0(a0,d0.l),a3
	move.l	32(sp),a1
	moveq	#0,d1
0:	moveq	#0,d0
	move.b	(a0)+,d0
	move.w	d0,d3
	lsr.w	#4,d0
	beq.s	4f
	cmp.w	#15,d0
	bne.s	2f
1:	move.b	(a0)+,d1
	add.w	d1,d0
	cmp.b	#255,d1
	beq.s	1b
2:	subq.w	#1,d0
3:	move.b	(a0)+,(a1)+
	dbra	d0,3b
4:	cmp.l	a3,a0
	bcc.s	9f
	move.b	(a0)+,d2
	move.b	(a0)+,d4
	lsl.w	#8,d4
	move.b	d2,d4
	moveq	#0,d2
	move.w	d4,d2
	move.l	a1,a2
	sub.l	d2,a2
	and.w	#15,d3
	cmp.w	#15,d3
	bne.s	6f
5:	move.b	(a0)+,d1
	add.w	d1,d3
	cmp.b	#255,d1
	beq.s	5b
6:	addq.w	#3,d3
7:	move.b	(a2)+,(a1)+
	dbra	d3,7b
	bra.s	0b
9:	movem.l	(sp)+,d2-d4/a2-a3
	rts
