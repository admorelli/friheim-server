// Copyright (c) rAthena Dev Teams - Licensed under GNU GPL
// For more information, see LICENCE in the main folder

/**
 * Custom Atcommands
 * Place the body of custom atcommands in this file.
 * Format:
 *	ACMD_FUNC(command_name)
 *	{
 *		<code>;
 *	}
 **/

//ACMD_FUNC(newcommand)
//{
//	clif_displaymessage(fd, "It works!");
//	clif_specialeffect(&sd->bl, EF_HEARTCASTING, AREA);
//	return 0;
//}

// Friheim Auction House: the dialogue itself is the script-bound @ah
// (bindatcmd in npc/custom/friheim/auction_house.txt), which intercepts
// before this base command. Registering the name here is what lets
// conf/atcommands.yml carry its help text and conf/groups.yml grant it
// to Players, so @help ah resolves instead of "Unknown Command".
// This body only runs if the script binding is absent.
ACMD_FUNC(ah)
{
	clif_displaymessage(fd, "Usage: @ah [search <name>|list|orders|mine|claims|history]");
	clif_displaymessage(fd, "Use /ah for the graphical Auction House window.");
	return 0;
}
