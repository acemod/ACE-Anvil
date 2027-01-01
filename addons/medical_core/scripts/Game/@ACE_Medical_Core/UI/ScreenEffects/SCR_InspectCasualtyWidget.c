//------------------------------------------------------------------------------------------------
modded class SCR_InspectCasualtyWidget : SCR_InfoDisplayExtended
{
	//------------------------------------------------------------------------------------------------
	//! Show fractures and currently applied tourniquets
	override void UpdateWidgetData()
	{
		super.UpdateWidgetData();
		
		if (!m_Target || !m_wCasualtyInspectWidget)
			return;
		
		SCR_InventoryDamageInfoUI damageInfoUI = SCR_InventoryDamageInfoUI.Cast(m_wCasualtyInspectWidget.FindHandler(SCR_InventoryDamageInfoUI));
		if (!damageInfoUI)
			return;
		
		SCR_CharacterDamageManagerComponent damageManager = SCR_CharacterDamageManagerComponent.Cast(m_Target.FindComponent(SCR_CharacterDamageManagerComponent));
		if (!damageManager)
			return;
		
		damageInfoUI.SetFractureStateVisible(damageManager.GetAimingDamage() > 0, damageManager.GetMovementDamage() > 0);
		ACE_Medical_UpdateTourniquets(damageManager);
	}

	//------------------------------------------------------------------------------------------------
	//! Refresh only during casualty inspection. A slot can replicate before its item timestamp.
	protected void ACE_Medical_UpdateTourniquets(SCR_CharacterDamageManagerComponent damageManager)
	{
		TextWidget summary = TextWidget.Cast(m_wCasualtyInspectWidget.FindAnyWidget("ACE_Medical_Tourniquets"));
		if (!summary)
			return;

		string text;
		SCR_TourniquetStorageComponent storage = SCR_TourniquetStorageComponent.Cast(m_Target.FindComponent(SCR_TourniquetStorageComponent));
		if (storage)
		{
			for (int i, count = storage.GetSlotsCount(); i < count; i++)
			{
				IEntity item = storage.Get(i);
				if (!item)
					continue;

				SCR_TourniquetStorageSlot slot = SCR_TourniquetStorageSlot.Cast(storage.GetSlot(i));
				if (!slot || !damageManager.GetGroupTourniquetted(slot.GetAssociatedHZGroup()))
					continue;

				string limb = ACE_Medical_GetLimbLabel(slot.GetAssociatedHZGroup());
				InventoryItemComponent inventoryItem = InventoryItemComponent.Cast(item.FindComponent(InventoryItemComponent));
				if (limb.IsEmpty() || !inventoryItem || !inventoryItem.GetUIInfo())
					continue;

				if (!text.IsEmpty())
					text += "\n";

				text += WidgetManager.Translate(limb) + " - " + WidgetManager.Translate(inventoryItem.GetUIInfo().GetName());
				text += ACE_Medical_GetTourniquetTime(item);
			}
		}

		summary.SetText(text);
		summary.SetVisible(!text.IsEmpty());
	}

	//------------------------------------------------------------------------------------------------
	protected string ACE_Medical_GetLimbLabel(ECharacterHitZoneGroup group)
	{
		switch (group)
		{
			case ECharacterHitZoneGroup.LEFTARM: return "#ACE_Medical-Tourniquet_LeftArm";
			case ECharacterHitZoneGroup.LEFTLEG: return "#ACE_Medical-Tourniquet_LeftLeg";
			case ECharacterHitZoneGroup.RIGHTARM: return "#ACE_Medical-Tourniquet_RightArm";
			case ECharacterHitZoneGroup.RIGHTLEG: return "#ACE_Medical-Tourniquet_RightLeg";
		}

		return string.Empty;
	}

	//------------------------------------------------------------------------------------------------
	//! Optional GC Visible Tourniquets API. Never substitute the observer's clock for a missing stamp.
	protected string ACE_Medical_GetTourniquetTime(IEntity item)
	{
		string componentName = "GCVT_ApplicationTimeComponent";
		typename stampType = componentName.ToType();
		if (!stampType)
			return string.Empty;

		ScriptComponent stamp = ScriptComponent.Cast(item.FindComponent(stampType));
		if (!stamp)
			return string.Empty;

		int appliedMinute = -1;
		if (!GetGame().GetScriptModule().Call(stamp, "GetAppliedMinute", false, appliedMinute))
			return string.Empty;

		if (appliedMinute < 0 || appliedMinute >= 1440)
			return string.Empty;

		int hour = appliedMinute / 60;
		int minute = appliedMinute % 60;
		return string.Format(" (%1%2)", hour, minute.ToString(2));
	}
	
	//------------------------------------------------------------------------------------------------
	//! Get global health from ACE getter
	override protected void GetDamageInfo(SCR_InventoryHitZonePointUI hitZonePointUI, IEntity targetEntity, inout float bleedingRate, inout array<bool> hZGroupsBleeding, inout int damageIntensity, inout bool regenerating, inout bool isTourniquetted, inout bool isSalineBagged, inout bool isMorphined)
	{
		super.GetDamageInfo(hitZonePointUI, targetEntity, bleedingRate, hZGroupsBleeding, damageIntensity, regenerating, isTourniquetted, isSalineBagged, isMorphined);
		
		ChimeraCharacter character = ChimeraCharacter.Cast(targetEntity);
		if (!character)
			return;

		SCR_CharacterDamageManagerComponent damageMan = SCR_CharacterDamageManagerComponent.Cast(character.GetDamageManager());
		if (!damageMan)
			return;
		
		float health = damageMan.ACE_Medical_GetHealthScaled();
		if (health == 1)
			damageIntensity = 0;
		else if (health < hitZonePointUI.m_fLowDamageThreshold)
			damageIntensity = 4;
		else if (health < hitZonePointUI.m_fMediumDamageThreshold)
			damageIntensity = 3;
		else if (health < hitZonePointUI.m_fHighDamageThreshold)
			damageIntensity = 2;
		else
			damageIntensity = 1;
	}
}
