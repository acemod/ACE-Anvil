//------------------------------------------------------------------------------------------------
class ACE_Overheating_BarrelContext : ACE_FrameJobScheduler_IObjectContext<ACE_Overheating_BarrelComponent>
{
	SCR_ChimeraCharacter m_pOwnerChar;
	ACE_Overheating_BarrelGlowEffectComponent m_pGlowEffect;
	ACE_Overheating_HelperAttachmentComponent m_pHelperAttachment;
	bool m_bIsChamberingPossible;
	
	//------------------------------------------------------------------------------------------------
	void ACE_Overheating_BarrelContext(ACE_Overheating_BarrelComponent object)
	{
		if (!object)
			return;

		// Leave the context invalid so the scheduler skips incomplete objects.
		MuzzleComponent muzzle = object.GetMuzzle();
		ACE_Overheating_BarrelComponentClass data = object.GetData();
		if (!muzzle || !data || data.GetBarrelHeatCapacity() <= 0)
			return;

		m_pOwnerChar = SCR_ChimeraCharacter.Cast(object.GetOwner().GetParent());
		m_bIsChamberingPossible = muzzle.IsChamberingPossible();
		m_pHelperAttachment = ACE_Overheating_HelperAttachmentComponent.Cast(muzzle.FindComponent(ACE_Overheating_HelperAttachmentComponent));
		m_pGlowEffect = ACE_Overheating_BarrelGlowEffectComponent.FromMuzzle(muzzle);
	}
	
	//------------------------------------------------------------------------------------------------
	override bool IsValid()
	{
		return m_pOwnerChar && m_pOwnerChar.GetPhysics() && super.IsValid();
	}
}
