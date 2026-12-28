| ST Disk Manager self-unpacking program stub - by TjLaZer 2026
| m68k-linux-gnu-as -m68000 --register-prefix-optional stub.s
start:	bra.w	go
	.ascii	"TJP1"
pH:	.long	0		| where the packed data is moved to
pP:	.long	0		| packed length, even
pTail:	.long	0		| where the unpacker is moved to
pT:	.long	0		| text
pD:	.long	0		| data
pS:	.long	0		| bss
pR:	.long	0		| first relocation, 0 = none
go:	movem.l	d0-d7/a0-a6,-(sp)
	lea	start(pc),a5
	movea.l	a5,a4
	adda.l	pTail(pc),a4
	movea.l	a4,a1
	lea	tail(pc),a0
	move.w	#(tailend-tail)/2-1,d0
1:	move.w	(a0)+,(a1)+
	dbra	d0,1b
	move.w	#127,d0		| 256 bytes of nops push old code out of the 68030 cache
2:	move.w	#0x4e71,(a1)+
	dbra	d0,2b
	lea	fin(pc),a0
	moveq	#(finend-fin)/2-1,d0
3:	move.w	(a0)+,(a1)+
	dbra	d0,3b
	movem.l	pT(pc),d4-d7
	lea	packed(pc),a0
	movea.l	a5,a1
	adda.l	pH(pc),a1
	move.l	pP(pc),d0
	adda.l	d0,a0
	adda.l	d0,a1
	lsr.l	#1,d0
4:	move.w	-(a0),-(a1)
	subq.l	#1,d0
	bne.s	4b
	movea.l	a1,a0
	movea.l	a5,a1
	jmp	(a4)

tail:	moveq	#-128,d0
lits:	bsr.s	gamma
1:	move.b	(a0)+,(a1)+
	subq.l	#1,d1
	bne.s	1b
	bsr.s	bit
	bcs.s	newoff
	bsr.s	gamma
copy:	movea.l	a1,a2
	suba.l	d2,a2
2:	move.b	(a2)+,(a1)+
	subq.l	#1,d1
	bne.s	2b
	bsr.s	bit
	bcc.s	lits
newoff:	bsr.s	gamma
	subq.l	#1,d1
	cmpi.w	#256,d1
	beq.s	done
	lsl.l	#8,d1
	move.b	(a0)+,d1
	move.l	d1,d2
	addq.l	#1,d2
	bsr.s	gamma
	addq.l	#1,d1
	bra.s	copy
gloop:	bsr.s	bit
	addx.l	d1,d1
	bra.s	gnext
gamma:	moveq	#1,d1
gnext:	bsr.s	bit
	bcc.s	gloop
	rts
bit:	add.b	d0,d0
	bne.s	1f
	move.b	(a0)+,d0
	addx.b	d0,d0
1:	rts

done:	movea.l	a5,a3
	adda.l	d4,a3		| data
	movea.l	a3,a2
	adda.l	d5,a2		| bss, where the relocation bytes are now
	movea.l	a2,a6
	tst.l	d7
	beq.s	norel
	move.l	a5,d1
	movea.l	a5,a1
	adda.l	d7,a1
1:	add.l	d1,(a1)
2:	moveq	#0,d0
	move.b	(a2)+,d0
	beq.s	norel
	cmpi.b	#1,d0
	bne.s	3f
	lea	254(a1),a1
	bra.s	2b
3:	adda.l	d0,a1
	bra.s	1b
norel:	movea.l	64(sp),a2	| basepage
	move.l	d4,12(a2)
	move.l	a3,16(a2)
	move.l	d5,20(a2)
	move.l	a6,24(a2)
	move.l	d6,28(a2)
	moveq	#0,d0
	move.l	a4,d1		| clear from the bss up to this code
	sub.l	a6,d1
	btst	#0,d1
	beq.s	4f
	move.b	d0,(a6)+
	subq.l	#1,d1
4:	btst	#1,d1
	beq.s	5f
	move.w	d0,(a6)+
5:	lsr.l	#2,d1
	beq.s	7f
6:	move.l	d0,(a6)+
	subq.l	#1,d1
	bne.s	6b
7:	move.l	a5,(tailend-tail)+256+(target-fin)(a4)
tailend:
fin:	movem.l	(sp)+,d0-d7/a0-a6
	.word	0x4ef9		| jmp to the program
target:	.long	0
finend:
packed:
