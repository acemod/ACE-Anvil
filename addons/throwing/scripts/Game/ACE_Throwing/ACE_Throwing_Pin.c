//------------------------------------------------------------------------------------------------
//! A local visual attached to the pulling hand. No weapon, physics or replication components.
class ACE_Throwing_Pin
{
	IEntity m_Item;
	protected IEntity m_Visual;
	protected TNodeId m_iPin;
	protected TNodeId m_iRing;
	protected TNodeId m_iFinger;
	protected int m_iMesh = -1;
	protected int m_iHolder = -1;
	protected int m_iAlternateRing = -1;
	protected bool m_bTransferred;

	//------------------------------------------------------------------------------------------------
	void ACE_Throwing_Pin(ChimeraCharacter character, IEntity item)
	{
		m_Item = item;
		if (!item.GetVObject() || !item.GetAnimation() || !character.GetAnimation())
			return;

		m_iFinger = character.GetAnimation().GetBoneIndex("LeftHandIndex3");
		m_iPin = item.GetAnimation().GetBoneIndex("g_pin");
		m_iRing = item.GetAnimation().GetBoneIndex("g_pinring");
		if (m_iFinger == -1 || m_iPin == -1 || m_iRing == -1)
			return;

		// Only isolate known mesh layouts. Unrecognized models retain their own animation.
		m_iMesh = GameAnimationUtils.FindMeshIndex(item, "FragGrenade_01_Ring");
		if (m_iMesh >= 0)
		{
			// The RGD-5 uses a second ring mesh at third-person viewing distances.
			m_iAlternateRing = GameAnimationUtils.FindMeshIndex(item, "SM_FragGrenade_02_Ring");
			return;
		}

		m_iMesh = GameAnimationUtils.FindMeshIndex(item, "ring");
		if (m_iMesh >= 0)
		{
			m_iHolder = GameAnimationUtils.FindMeshIndex(item, "ringHolder");
			if (m_iHolder < 0)
				m_iMesh = -1;
			return;
		}

		m_iMesh = GameAnimationUtils.FindMeshIndex(item, "SafeClip");
	}

	//------------------------------------------------------------------------------------------------
	protected bool Hide(string name)
	{
		int index = GameAnimationUtils.FindMeshIndex(m_Visual, name);
		if (index < 0)
			return false;

		GameAnimationUtils.ShowMesh(m_Visual, index, false);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected bool Prepare(ChimeraCharacter character)
	{
		m_Visual = GetGame().SpawnEntity(GenericEntity, character.GetWorld());
		if (!m_Visual)
			return false;

		m_Visual.SetObject(m_Item.GetVObject(), "");
		if (m_iHolder >= 0)
		{
			if (!Hide("body") || !Hide("leaver") || !Hide("SafetyPin"))
				return false;
		}
		else if (GameAnimationUtils.FindMeshIndex(m_Item, "SafeClip") >= 0)
		{
			if (!Hide("Body") || !Hide("Lever"))
				return false;
		}
		else if (!Hide("SM_FragGrenade_02") || !Hide("SM_FragGrenade_02_SafetyLever"))
			return false;

		// Let the render object initialize during the native pull. Only the meshes
		// switch visibility at handoff, so a newly spawned object cannot fade in there.
		ShowPin(m_Visual, false);
		character.AddChild(m_Visual, m_iFinger, EAddChildFlags.AUTO_TRANSFORM);
		m_Visual.SetFlags(EntityFlags.VISIBLE);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected bool Transfer(ChimeraCharacter character)
	{
		// Transfer the pulled ring's orientation once. The finger alone drives it from here.
		vector bind[4], ring[4], finger[4], body[4], item[4];
		if (!m_Visual.GetAnimation() || !m_Visual.GetAnimation().GetBoneMatrix(m_iRing, bind))
			return false;
		if (!m_Item.GetAnimation().GetBoneMatrix(m_iRing, ring) || !character.GetAnimation().GetBoneMatrix(m_iFinger, finger))
			return false;

		m_Item.GetWorldTransform(item);
		character.GetWorldTransform(body);
		vector ringWorld[4], fingerWorld[4], grip[4], identity[4], inverseBind[4], local[4];
		Math3D.MatrixMultiply4(item, ring, ringWorld);
		Math3D.MatrixMultiply4(body, finger, fingerWorld);
		Math3D.MatrixInvMultiply4(fingerWorld, ringWorld, grip);
		grip[3] = vector.Zero;
		Math3D.MatrixIdentity4(identity);
		Math3D.MatrixInvMultiply4(bind, identity, inverseBind);
		Math3D.MatrixMultiply4(grip, inverseBind, local);
		m_Visual.SetLocalTransform(local);
		ShowPin(m_Visual, true);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	void Update(ChimeraCharacter character)
	{
		if (m_iMesh < 0)
			return;

		if (!m_Visual && (m_bTransferred || !Prepare(character)))
		{
			delete m_Visual;
			m_iMesh = -1;
			return;
		}

		if (!m_bTransferred)
		{
			vector pin[4];
			if (!m_Item.GetAnimation().GetBoneLocalMatrix(m_iPin, pin) || pin[3].LengthSq() < 0.0225)
				return;

			if (!Transfer(character))
				return;

			m_bTransferred = true;
		}

		// Pose changes can restore the original mesh during the hold.
		ShowPin(m_Item, false);
	}

	//------------------------------------------------------------------------------------------------
	protected void ShowPin(IEntity entity, bool visible)
	{
		GameAnimationUtils.ShowMesh(entity, m_iMesh, visible);
		if (m_iAlternateRing >= 0)
			GameAnimationUtils.ShowMesh(entity, m_iAlternateRing, visible);
		if (m_iHolder >= 0)
			GameAnimationUtils.ShowMesh(entity, m_iHolder, visible);
	}

	//------------------------------------------------------------------------------------------------
	void ~ACE_Throwing_Pin()
	{
		delete m_Visual;
	}
}
