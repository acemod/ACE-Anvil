//------------------------------------------------------------------------------------------------
//! Navmesh traversal uses the first registered action. The continuous Adjust action cannot
//! service an instant use request, so keep this entry first in Door_Base.additionalActions.
class ACE_Doors_UseDoorAction : ScriptedUserAction
{
	protected SCR_DoorUserAction m_DoorAction;

	//------------------------------------------------------------------------------------------------
	override bool CanBeShownScript(IEntity user)
	{
		return false;
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBePerformedScript(IEntity user)
	{
		if (!Replication.IsServer() || !ChimeraCharacter.Cast(user) || EntityUtils.IsPlayer(user))
			return false;

		if (!m_DoorAction)
			m_DoorAction = SCR_AIOpenDoor.FindDoorUserAction(GetOwner());

		return m_DoorAction && !m_DoorAction.WasDisabledByServer() && m_DoorAction.CanBePerformed(user);
	}

	//------------------------------------------------------------------------------------------------
	override void PerformAction(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		if (pOwnerEntity != GetOwner() || !CanBePerformedScript(pUserEntity))
			return;

		m_DoorAction.PerformAction(pOwnerEntity, pUserEntity);
	}
}
