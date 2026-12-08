#ifndef GAME_CLIENT_COMPONENTS_RCLIENT_RCLIENT_H
#define GAME_CLIENT_COMPONENTS_RCLIENT_RCLIENT_H

#include <engine/http.h>
#include <engine/shared/console.h>

#include <game/client/component.h>
#include <game/client/components/chat.h>

#include <string>
#include <vector>

namespace ChatThings
{
	struct STranslateLangs
	{
		const char *m_LangCode;
		const char *m_LangName;
	};
}

class CRClient : public CComponent
{
	//Find/Copy Skin
	static void ConFindPlayerFromDdstats(IConsole::IResult *pResult, void *pUserData);
	static void ConFindSkinFromDdstats(IConsole::IResult *pResult, void *pUserData);
	static void ConCopySkinFromDdstats(IConsole::IResult *pResult, void *pUserData);
	static void ConFindSkin(IConsole::IResult *pResult, void *pUserData);
	static void ConCopySkin(IConsole::IResult *pResult, void *pUserData);
	static void ConFindPlayer(IConsole::IResult *pResult, void *pUserData);
	static void ConCopyColor(IConsole::IResult *pResult, void *pUserData);
	static void ConBackupPlayerProfile(IConsole::IResult *pResult, void *pUserData);
	std::shared_ptr<IHttpRequest> m_pRClientDDstatsTask = nullptr;
	void FetchRclientDDstatsProfile();
	void FinishRclientDDstatsProfile();
	void ResetRclientDDstatsProfile();
	char m_DDstatsSearchNickname[32];
	int m_DDstatsSearchType = 0; //1-FindPlayer 2-FindSkin 3-CopySkin
	char m_PlayerSkinBeforeCopyPlayer[42];
	int m_PlayerUseCustomColorBeforeCopyPlayer = 0;
	int m_PlayerBodyColorBeforeCopyPlayer = 0;
	int m_PlayerFeetColorBeforeCopyPlayer = 0;
	char m_DummySkinBeforeCopyPlayer[42];
	int m_DummyUseCustomColorBeforeCopyPlayer = 0;
	int m_DummyBodyColorBeforeCopyPlayer = 0;
	int m_DummyFeetColorBeforeCopyPlayer = 0;

	//Dummy clan
	void DummyConnectedClan(bool IsDummyConnected);
	bool m_DummyConnectedPrevState = true;

	//Tracker
	static void ConTrackerAdd(IConsole::IResult *pResult, void *pUserData);
	static void ConTrackerRemove(IConsole::IResult *pResult, void *pUserData);
	static void ConTrackerReset(IConsole::IResult *pResult, void *pUserData);

	//Binds
	static void ConToggle45Degrees(IConsole::IResult *pResult, void *pUserData);
	static void ConToggleSmallSens(IConsole::IResult *pResult, void *pUserData);
	static void ConToggleDeepfly(IConsole::IResult *pResult, void *pUserData);
	bool m_DeepflyEnabled;
	bool m_SmallSensEnabled;
	bool m_Smallsenstogglelastinput;
	int m_Small45OldSens = -1;
	bool m_45degreesEnabled;
	int m_45degreesDistanceOld = -1;
	bool m_45degreestogglelastinput;
	void ResetBinds();

	// Message Filter
	static void ConAddCensorWord(IConsole::IResult *pResult, void *pUserData);
	static void ConRemoveCensorWord(IConsole::IResult *pResult, void *pUserData);
	static void ConPrintCensorList(IConsole::IResult *pResult, void *pUserData);
	std::vector<std::string> m_CensorWordsList;
	std::unordered_map<std::string, std::string> m_FilteredMessagesCache;
	static void ConchainResetCensorListCache(IConsole::IResult *pResult, void *pUserData, IConsole::FCommandCallback pfnCallback, void *pCallbackUserData);

	// FindHours
	static void ConPlayerFindHours(IConsole::IResult *pResult, void *pUserData);
	bool m_FindHoursWriteInChat = false;

	// Find time
	static void ConPlayerFindTime(IConsole::IResult *pResult, void *pUserData);
	char m_MapNameH[256];

	// Streamer mod
	bool m_ScreenSharePrivacyOld = false;

	//Aspect Ratio
	static void ConForceAspect(IConsole::IResult *pResult, void *pUserData);

	//Translate
	static void ConAddLanguage(IConsole::IResult *pResult, void *pUserData);
	static void ConResetLanguages(IConsole::IResult *pResult, void *pUserData);

	//Find checkpoint/finish
	static void ConGotoTeleCursor(IConsole::IResult *pResult, void *pUserData);
	static void ConGotoFinishCursor(IConsole::IResult *pResult, void *pUserData);

	// Spectator moves
	static void ConSpecGoUp(IConsole::IResult *pResult, void *pUserData);
	static void ConSpecGoDown(IConsole::IResult *pResult, void *pUserData);
	static void ConSpecGoRight(IConsole::IResult *pResult, void *pUserData);
	static void ConSpecGoLeft(IConsole::IResult *pResult, void *pUserData);
	bool m_SpecMoveUp = false;
	bool m_SpecMoveDown = false;
	bool m_SpecMoveRight = false;
	bool m_SpecMoveLeft = false;

	// 2nd client
	static void ConLaunchSecondClient(IConsole::IResult *pResult, void *pUserData);

	// Fetch bestclient users
	uint64_t m_LastBCFetchTime = 0;
	struct SBestClientUser
	{
		int ClientId;
		bool IsFake;
		bool IsLight;
	};
	std::vector<SBestClientUser> m_vBcUsers;
	std::shared_ptr<IHttpRequest> m_pRClientBCFetchListTask = nullptr;
	void FetchRclientBCFetchList();
	void FinishRclientBCFetchList();
	void ResetRclientBCFetchList();

	// Test function
	static void ConRClientTestFunction(IConsole::IResult *pResult, void *pUserData);

	// DuckDuckGo vqd parse
	std::shared_ptr<IHttpRequest> m_pRClientVqdTask = nullptr;
	void FetchDuckDuckGoVqd();
	void FinishDuckDuckGoVqd();
	void ResetDuckDuckGoVqdTask();
	static void ConchainCheckBackend(IConsole::IResult *pResult, void *pUserData, IConsole::FCommandCallback pfnCallback, void *pCallbackUserData);
	uint64_t m_LastDDGFetchTime = 0;

	// Spec Command
	static void ConSpecCommandFunc(IConsole::IResult *pResult, void *pUserData);

	// Crash Client
	static void ConCrashClientFunc(IConsole::IResult *pResult, void *pUserData);

	// Send no translate
	static void ConRcSayNoTranslate(IConsole::IResult *pResult, void *pUserData);

	// Send Pos
	static void ConRcSendMyPos(IConsole::IResult *pResult, void *pUserData);

	// Favorite Maps
	struct SFavoritesMaps
	{
		std::string m_MapName;
		std::string m_MapperNickname;
		std::string m_Community;
		int64_t m_FavoriteTime;
	};
	std::vector<SFavoritesMaps> m_SFavoritesMaps;
	static void ConAddFavoriteMap(IConsole::IResult *pResult, void *pUserData);
	static void ConRemoveFavoriteMap(IConsole::IResult *pResult, void *pUserData);

	// Mute by part nickname
	std::vector<std::string> m_vFoeNameParts;
	std::vector<std::string>::iterator FindFoeNamePart(const char *pPart);
	static void ConAddFoePart(IConsole::IResult *pResult, void *pUserData);
	static void ConRemoveFoePart(IConsole::IResult *pResult, void *pUserData);
	static void ConFoeParts(IConsole::IResult *pResult, void *pUserData);

public:
	CRClient();
	int Sizeof() const override { return sizeof(*this); }
	void OnInit() override;
	void OnMessage(int MsgType, void *pRawMsg) override;
	void OnConsoleInit() override;
	void OnRender() override;
	void OnReset() override;
	void OnStateChange(int NewState, int OldState) override;
	void OnShutdown() override;
	void OnNewSnapshot() override;

	//Tracker
	struct SPlayerList
	{
		int m_ClientId;
		std::string m_Nickname;
	};
	std::vector<SPlayerList> m_vPlayersInTracker;
	void TrackerClientIdRemove(int ClientId);
	void TrackerClientIdAdd(int ClientId);
	bool TrackerIsTracked(int ClientId);

	//Binds
	static void ConfigSaveCallback(IConfigManager *pConfigManager, void *pUserData);
	void ToggleDeepFly(bool Enable, const char *CurBind, bool NeedEcho = true);
	void ToggleSmallSens(bool Enable, bool NeedEcho = true);
	void Toggle45Degrees(bool Enable, bool NeedEcho = true);

	// Message Filter
	const char *FilterMessage(const char *Message, bool IsChat = false, int ClientId = -1);

	// Translate
	class CLineTranslate
	{
	public:
		CLineTranslate();
		char m_aText[256];
		int m_WorkId = -1; // 0-ChatSend
		int m_JobIntVariable = -1;
		std::shared_ptr<CTranslateResponse> m_pTranslateResponse;
	};
	void DoTranslateWork(CTranslateResponse &TranslatedClass, CLineTranslate &LineForTranslate);

	// Version
	std::shared_ptr<IHttpRequest> m_pRClientInfoTask = nullptr;
	void FetchRClientInfo();
	void FinishRClientInfo();
	void ResetRClientInfoTask();
	bool NeedUpdate();
	bool m_FetchedRClientInfo = false;
	char m_aVersionStr[10] = "0";

	// Warlist
	bool IsInWarlist(int ClientId, int Index);

	// Copy Skin
	void ApplySkinToPlayer(const char *Skin, int CustomColor, int SkinColorBodyint, int SkinColorFeetint);
	void ApplyColorToPlayer(int CustomColor, int SkinColorBodyint, int SkinColorFeetint);

	// Find Hours
	std::shared_ptr<IHttpRequest> m_pRClientDDstatsTaskFindHours = nullptr;
	void FetchRclientDDstatsFindHours(const char *PlayerNickname, const char *WriteInChat);
	void FinishRclientDDstatsFindHours();
	void ResetRclientDDstatsFindHours();

	// Find Time
	std::shared_ptr<IHttpRequest> m_pRClientDDstatsTaskFindTime = nullptr;
	void FetchRclientDDstatsFindTime(const char *PlayerNickname, const char *MapName);
	void FinishRclientDDstatsFindTime();
	void ResetRclientDDstatsFindTime();

	// Scoreboard/Chat height
	float GetScoreboardHeight(bool IsDefaultRender, bool IsBigger, int ClientId = -1);
	float GetChatHeight(int ClientId);

	// Hud
	int GetCheckpointId();

	// Chat Commands
	const char *FixLayoutLine(const char *Line);
	std::unordered_map<std::string, std::string> m_FixLayoutListCache;

	// Reset RClient ChatBinds
	void ResetRClientChatBinds();
	bool RemoveChatBindCommand(const char *pCommand);

	// Aspect Ratio
	void SetForcedAspectRatio();

	// Translate
	std::vector<ChatThings::STranslateLangs> m_LatestLangsList;
	std::vector<const char *> m_SLangDropDownNames;
	void AddNewLanguage(ChatThings::STranslateLangs Lang);
	ChatThings::STranslateLangs GetLanguageName(const char *pCode);
	void ResetLanguages();

	// Animation
	static float EaseInOutQuad(const float T) { return T == 0.0f ? 0.0f : T == 1.0f ? 1.0f :
											  ((T < 0.5f) ? (2.0f * T * T) : (1.0f - std::pow(-2.0f * T + 2.0f, 2) / 2.0f)); }

	// Chat Checking
	void ChatCheckingMessages(CNetMsg_Sv_Chat *pMsg);

	// Anti UnSpec
	bool AntiUnSpec();
	bool m_ConfirmUnSpec = false;

	// Sorting players
	const CNetObj_PlayerInfo *GetSortedPlayersScoreboard(int SwitchNum, int ClientId);
	const CNetObj_PlayerInfo *GetSortedPlayersSpectator(int SwitchNum, int ClientId);
	const CNetObj_PlayerInfo **GetSortedPlayersSpectatorArray(int SwitchNum);

	// Saves Reader
	int GetSavesAmount(const char *MapName);

	// Gun Volume
	float GetMultiplySoundVolume(int SoundId);

	// Alpha in spec
	bool IsOtherTeamAlpha(int ClientId) const;

	// Highlight Players
	bool IsNeedHighlightPlayer(const char *PlayerName);
	void AddHighlightPlayer(const char *PlayerName);
	void RemoveHighlightPlayer(const char *PlayerName);
	void ResetHighlightPlayer();
	std::vector<std::string> m_HighLightPlayersList;

	// DuckDuckGo vqd parse
	char m_aDuckDuckGoVqd[64] = "";
	bool m_FetchedDuckDuckGoVqd = false;
	const char *GetDDGVqd();

	int GetWeaponSlot(int Value);

	// Ui
	CUIRect *GetRealScreen();
	CUIRect m_RealScreen;

	// Crash Client
	bool m_CrashClientConfirm = false;
	void RcCrashClient();

	// Menus
	void OnMenuSetActive(bool Active);

	// Send Pos
	void RcSendMyPos();

	// Favorite Maps
	const std::vector<SFavoritesMaps> &FavoriteMaps() const { return m_SFavoritesMaps; }
	void AddFavoriteMap(const char *MapName, const char *MapperNick, const char *Community, int64_t Timestamp = -1);
	void RemoveFavoriteMap(const char *MapName, int64_t Timestamp = -1);
	void RemoveFavoriteMapByIndex(int Index);
	bool IsMapFavorite(const char *MapName);

	// Mute by part nickname
	bool MatchesFoeNamePart(const char *pName) const;
};

#endif // GAME_CLIENT_COMPONENTS_RCLIENT_RCLIENT_H
