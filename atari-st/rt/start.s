| Start-up, system calls and fast memory routines - by TjLaZer 2026
	.text
	.globl	_start,gemdos_,bios_,xbios_,aes_trap,vdi_trap,memcpy,memset,memmove,memcmp,superexec,forcemch,basepage,Tos_exit,csum
_start:	move.l	4(sp),a5		| basepage
	cmpa.w	#0,a0
	move.l	a5,basepage
	move.l	12(a5),d0
	add.l	20(a5),d0
	add.l	28(a5),d0
	add.l	#256,d0
	lea	stack_top,sp
	move.l	d0,-(sp)
	move.l	a5,-(sp)
	clr.w	-(sp)
	move.w	#0x4a,-(sp)		| Mshrink
	trap	#1
	lea	12(sp),sp
	suba.l	a6,a6
	jsr	main
	move.l	d0,-(sp)
	bsr	Tos_exit
Tos_exit:
	move.w	6(sp),-(sp)
	move.w	#0x4c,-(sp)
	trap	#1
| long xxx_(const short *w, int n): push the words, then trap
	.macro	tcall name,num
\name:	movem.l	d2/a2-a3,-(sp)
	move.l	16(sp),a0
	move.l	20(sp),d0
	move.l	sp,a3
	add.w	d0,d0
	adda.w	d0,a0
	lsr.w	#1,d0
	subq.w	#1,d0
1:	move.w	-(a0),-(sp)
	dbra	d0,1b
	trap	#\num
	move.l	a3,sp
	movem.l	(sp)+,d2/a2-a3
	rts
	.endm
	tcall	gemdos_,1
	tcall	bios_,13
	tcall	xbios_,14
aes_trap:
	movem.l	d2/a2,-(sp)
	move.l	#aespb,d1
	move.w	#200,d0
	trap	#2
	movem.l	(sp)+,d2/a2
	rts
vdi_trap:
	movem.l	d2/a2,-(sp)
	move.l	#vdipb,d1
	moveq	#115,d0
	trap	#2
	movem.l	(sp)+,d2/a2
	rts
superexec:				| void superexec(void (*f)(void))
	move.l	4(sp),d0
	movem.l	d2/a2,-(sp)
	move.l	d0,-(sp)
	move.w	#38,-(sp)
	trap	#14
	addq.l	#6,sp
	movem.l	(sp)+,d2/a2
	rts
| make GEMDOS notice that the floppy in drive mchdev was changed (call through superexec)
forcemch:
	move.l	0x47e.w,oldmch
	move.l	0x472.w,oldbpb
	move.l	#newmch,0x47e.w
	move.l	#newbpb,0x472.w
	rts
newmch:	move.w	4(sp),d0
	cmp.w	mchdev+2,d0
	bne.s	1f
	moveq	#2,d0
	rts
1:	move.l	oldmch,-(sp)
	rts
newbpb:	move.w	4(sp),d0
	cmp.w	mchdev+2,d0
	bne.s	1f
	move.l	oldmch,0x47e.w
	move.l	oldbpb,0x472.w
1:	move.l	oldbpb,-(sp)
	rts

memcpy:	move.l	4(sp),a1
	move.l	8(sp),a0
	move.l	12(sp),d0
cpy:	beq.s	9f
	move.l	a0,d1
	btst	#0,d1
	beq.s	1f
	move.l	a1,d1
	btst	#0,d1
	beq.s	7f
	move.b	(a0)+,(a1)+
	subq.l	#1,d0
	bra.s	2f
1:	move.l	a1,d1
	btst	#0,d1
	bne.s	7f
2:	move.l	d0,d1
	lsr.l	#5,d1
	beq.s	4f
3:	move.l	(a0)+,(a1)+
	move.l	(a0)+,(a1)+
	move.l	(a0)+,(a1)+
	move.l	(a0)+,(a1)+
	move.l	(a0)+,(a1)+
	move.l	(a0)+,(a1)+
	move.l	(a0)+,(a1)+
	move.l	(a0)+,(a1)+
	subq.l	#1,d1
	bne.s	3b
4:	andi.l	#31,d0
7:	tst.l	d0
	beq.s	9f
8:	move.b	(a0)+,(a1)+
	subq.l	#1,d0
	bne.s	8b
9:	move.l	4(sp),d0
	rts
memmove:
	move.l	4(sp),a1
	move.l	8(sp),a0
	move.l	12(sp),d0
	cmpa.l	a0,a1
	bls.s	cpy0
	move.l	a0,d1
	add.l	d0,d1
	cmp.l	a1,d1
	bls.s	cpy0
	adda.l	d0,a0
	adda.l	d0,a1
	tst.l	d0
	beq.s	9b
1:	move.b	-(a0),-(a1)
	subq.l	#1,d0
	bne.s	1b
	bra.s	9b
cpy0:	tst.l	d0
	bra	cpy
memset:	move.l	4(sp),a0
	move.b	11(sp),d1
	move.l	12(sp),d0
	beq.s	9f
	movem.l	d2-d3,-(sp)
	move.l	a0,d2
	btst	#0,d2
	beq.s	1f
	move.b	d1,(a0)+
	subq.l	#1,d0
1:	move.b	d1,d2
	lsl.w	#8,d2
	move.b	d1,d2
	move.w	d2,d3
	swap	d2
	move.w	d3,d2
	move.l	d0,d3
	lsr.l	#4,d3
	beq.s	3f
2:	move.l	d2,(a0)+
	move.l	d2,(a0)+
	move.l	d2,(a0)+
	move.l	d2,(a0)+
	subq.l	#1,d3
	bne.s	2b
3:	andi.w	#15,d0
	bra.s	5f
4:	move.b	d1,(a0)+
5:	dbra	d0,4b
	movem.l	(sp)+,d2-d3
9:	move.l	4(sp),d0
	rts
memcmp:	move.l	4(sp),a0
	move.l	8(sp),a1
	move.l	12(sp),d1
	beq.s	2f
1:	cmpm.b	(a1)+,(a0)+
	bne.s	3f
	subq.l	#1,d1
	bne.s	1b
2:	moveq	#0,d0
	rts
3:	moveq	#1,d0
	bcc.s	4f
	moveq	#-1,d0
4:	rts
csum:	move.l	4(sp),a0		| unsigned csum(const void *p, long words): 16-bit big-endian sum
	move.l	8(sp),d1
	moveq	#0,d0
1:	add.w	(a0)+,d0
	subq.l	#1,d1
	bne.s	1b
	rts
	.bss
	.globl	mchdev
	.even
basepage:	.ds.l	1
oldmch:	.ds.l	1
oldbpb:	.ds.l	1
mchdev:	.ds.l	1
	.ds.b	20000
stack_top:
	.ds.l	4
| samples on the sound chip, from timer A
	.text
	.globl	psgint,psgpos,psgend,psgtab
psgint:	movem.l	d0/a0,-(sp)
	move.l	psgpos,a0
	cmpa.l	psgend,a0
	bcc.s	1f
	moveq	#0,d0
	move.b	(a0)+,d0
	move.l	a0,psgpos
	add.w	d0,d0
	add.w	d0,d0
	lea	psgtab,a0
	adda.w	d0,a0
	move.b	#8,0xffff8800.w
	move.b	(a0)+,0xffff8802.w
	move.b	#9,0xffff8800.w
	move.b	(a0)+,0xffff8802.w
	move.b	#10,0xffff8800.w
	move.b	(a0),0xffff8802.w
1:	movem.l	(sp)+,d0/a0
	move.b	#0xdf,0xfffffa0f.w
	rte
	.bss
	.even
psgpos:	.ds.l	1
psgend:	.ds.l	1
psgtab:	.ds.b	1024
