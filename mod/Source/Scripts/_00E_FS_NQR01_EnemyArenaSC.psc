Scriptname _00E_FS_NQR01_EnemyArenaSC extends ObjectReference  

Event OnUpdate()

	bReady = True

EndEvent

Event OnHit(ObjectReference akAggressor, Form akSource, Projectile akProjectile, bool abPowerAttack, bool abSneakAttack, bool abBashAttack, bool abHitBlocked)
	
	If !EnderalAllTogether.RunsHere() ; EAT: the commentator speaks on the leader's game; the voice relay brings it
		Return
	EndIf

	; EAT: a remark once a fighter is down replaces the next fight's introduction, on this game only
	Actor kFighter = (Self as ObjectReference) as Actor
	If kFighter && (kFighter.IsDead() || kFighter.IsBleedingOut())
		Return
	EndIf

	If bReady
		
		if Utility.RandomInt(1, 100 ) >= 50
		
			if _00E_FS_NQR01_IsCommentatorTalking.GetValueInt() == 0

				_00E_FS_NQR01_IsCommentatorTalking.SetValueInt(1)
				bReady = False
				Arena_Battle_Commentator.GetReference().Say(FS_NQR01_D07_CommentatorBranchTopic_PlayerAttack)
				RegisterForSingleUpdate(3)
				
			EndIf
			
		EndIf
	
	EndIf
	
EndEvent

bool bReady = True

Topic Property FS_NQR01_D07_CommentatorBranchTopic_PlayerAttack Auto

GlobalVariable Property _00E_FS_NQR01_IsCommentatorTalking Auto

ReferenceAlias Property Arena_Battle_Commentator Auto
