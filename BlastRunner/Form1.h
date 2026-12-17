#pragma once
#include "map.h"
#include "player.h"
#include "weapon.h"
#include "enemy.h"
#include "level.h"
#include "account.h"

namespace BlastRunner {

	using namespace System;
	using namespace System::ComponentModel;
	using namespace System::Collections;
	using namespace System::Windows::Forms;
	using namespace System::Data;
	using namespace System::Drawing;

	const int SCREEN_W = 800;   // 25 tiles
	const int SCREEN_H = 480;   // 15 tiles
	const float CAMERA_SPEED = 12.0f;   // px per tick
	const int LEVEL_COUNT = 2;

	// which screen is shown
	enum { SCREEN_TITLE = 0, SCREEN_CONTROLS = 1, SCREEN_SELECT = 2, SCREEN_GAME = 3,
	       SCREEN_LOGIN = 4, SCREEN_RANKING = 5 };
	const int MENU_COUNT = 5;   // START, RANKING, CONTROLS, LOG OUT, EXIT
	const int RANK_ROWS = 10;   // names shown on the ranking screen

	// login screen: what has the keyboard focus
	enum { FIELD_NAME = 0, FIELD_PASS = 1, FIELD_CONFIRM = 2, FIELD_BUTTON = 3 };

	// horror effect (drawing only, no change to the game rules)
	const float DARK_MAX = 0.95f;      // how dark the screen gets
	const float DARK_IN = 0.15f;       // lights go out quickly ...
	const float DARK_OUT = 0.04f;      // ... and come back slowly
	const float DARK_HOLD = 0.6f;      // seconds of darkness after the attack ends
	// player pictures (sprites folder): drawn 32 x 32, feet on the bottom row, facing right
	const int SPRITE_SIZE = 32;
	const int HAND_X = 22;      // where the gun starts in the 32 x 32 picture
	const int HAND_Y = 17;      // height of the middle of the gun
	const int MAX_RUN_FRAMES = 4;

	const int LIGHT_POINTS = 90;       // rays cast from the player for the light (DDA)

	public ref class Form1 : public System::Windows::Forms::Form
	{
	public:
		Form1(void)
		{
			InitializeComponent();
			InitGame();
		}

	protected:
		~Form1()
		{
			if (components)
			{
				delete components;
			}
		}

	private:
		System::ComponentModel::Container^ components;
		System::Windows::Forms::Timer^ gameTimer;

		// ---------- game state ----------
		float cameraX;              // left edge of the screen in world pixels
		bool keyLeft, keyRight, keyJump, keyShoot;
		bool jumpTap, shootTap;     // a key pressed and released between two updates still counts
		bool paused;
		bool showAlgo;              // F1: draw the BFS paths and lines of sight
		int lastRank;               // rank of the last clear time (1 = new record, 0 = not in top 5)

		// ---------- fixed time step ----------
		System::Diagnostics::Stopwatch^ gameClock;
		double lastTime;            // seconds, from gameClock
		double accumulator;         // real time not yet simulated

		// ---------- menus ----------
		int screen;                 // SCREEN_TITLE / CONTROLS / SELECT / GAME
		int menuIndex;              // selected item on the title screen
		int selectIndex;            // selected level on the level select screen
		int currentLevel;           // 0 = level 1, 1 = level 2
		int frameCount;             // used for blinking text
		bool clearRecorded;
		array<String^>^ menuNames;

		// ---------- accounts ----------
		String^ inputName;          // text typed on the login screen
		String^ inputPass;
		String^ inputConfirm;
		int loginMode;              // 0 = log in, 1 = create account
		int loginFocus;             // FIELD_NAME, FIELD_PASS, FIELD_CONFIRM or FIELD_BUTTON
		String^ loginMessage;
		bool loginError;
		int currentAccount;         // index in accounts, -1 = nobody logged in
		String^ saveFile;           // save_<name>.dat of the account
		int rankingLevel;           // level shown on the ranking screen
		int lastWorldRank;          // rank among all accounts after the last clear
		array<String^>^ levelNames;

		// ---------- horror effect ----------
		float darkness;             // 0 = normal, DARK_MAX = lights out
		float darkHold;             // keeps the lights off for a moment
		int shakeX, shakeY;         // screen shake while a ghost attacks
		System::Random^ rng;

		// ---------- drawing tools ----------
		System::Drawing::Font^ hudFont;
		System::Drawing::Font^ bigFont;
		System::Drawing::Font^ titleFont;
		SolidBrush^ zoneBrush;
		SolidBrush^ darkBrush;
		Pen^ goldPen;
		Pen^ pathPen;
		Pen^ seePen;
		Pen^ blockedPen;
		array<String^>^ weaponNames;

		// ---------- player pictures (null = not found, the old shapes are drawn) ----------
		Bitmap^ idleRight;   Bitmap^ idleLeft;
		Bitmap^ jumpRight;   Bitmap^ jumpLeft;
		array<Bitmap^>^ runRight;
		array<Bitmap^>^ runLeft;
		int runCount;
		array<Bitmap^>^ gunRight;   // index = PISTOL, SHOTGUN, MACHINE_GUN
		array<Bitmap^>^ gunLeft;

#pragma region Windows Form Designer generated code
		void InitializeComponent(void)
		{
			this->components = gcnew System::ComponentModel::Container();
			this->SuspendLayout();
			this->ClientSize = System::Drawing::Size(800, 480);
			this->Name = L"Form1";
			this->Text = L"Blast Runner";
			this->ResumeLayout(false);
		}
#pragma endregion

		// =====================================================
		// setup
		// =====================================================
		void InitGame()
		{
			this->DoubleBuffered = true;   // draw off-screen first: no flicker
			this->FormBorderStyle = System::Windows::Forms::FormBorderStyle::FixedSingle;
			this->MaximizeBox = false;
			this->BackColor = Color::SkyBlue;

			this->KeyDown += gcnew KeyEventHandler(this, &Form1::Form1_KeyDown);
			this->KeyUp += gcnew KeyEventHandler(this, &Form1::Form1_KeyUp);
			this->KeyPress += gcnew KeyPressEventHandler(this, &Form1::Form1_KeyPress);
			this->Paint += gcnew PaintEventHandler(this, &Form1::Form1_Paint);
			this->MouseMove += gcnew MouseEventHandler(this, &Form1::Form1_MouseMove);
			this->MouseClick += gcnew MouseEventHandler(this, &Form1::Form1_MouseClick);
			this->Deactivate += gcnew EventHandler(this, &Form1::Form1_Deactivate);

			hudFont = gcnew System::Drawing::Font("Arial", 12.0f, FontStyle::Bold);
			bigFont = gcnew System::Drawing::Font("Arial", 28.0f, FontStyle::Bold);
			titleFont = gcnew System::Drawing::Font("Arial", 48.0f, FontStyle::Bold);
			zoneBrush = gcnew SolidBrush(Color::FromArgb(150, 255, 0, 0));
			darkBrush = gcnew SolidBrush(Color::FromArgb(160, 0, 0, 0));
			goldPen = gcnew Pen(Color::Gold, 4.0f);
			pathPen = gcnew Pen(Color::Cyan, 2.0f);
			seePen = gcnew Pen(Color::Lime, 2.0f);
			blockedPen = gcnew Pen(Color::Red, 2.0f);
			blockedPen->DashStyle = System::Drawing::Drawing2D::DashStyle::Dash;
			weaponNames = gcnew array<String^> { "Pistol", "Shotgun", "Machine gun" };
			LoadPlayerSprites();

			menuNames = gcnew array<String^> { "START", "RANKING", "CONTROLS", "LOG OUT", "EXIT" };
			levelNames = gcnew array<String^> { "Weapons and Enemies", "The Boss" };
			// accounts; the progress is loaded when somebody logs in
			LoadAccounts("accounts.dat");
			ResetProgress(&progress);
			currentAccount = -1;
			saveFile = "";
			inputName = inputPass = inputConfirm = "";
			loginMode = 0;
			loginFocus = FIELD_NAME;
			loginMessage = "";
			loginError = false;
			rankingLevel = 0;
			lastWorldRank = 0;

			keyLeft = keyRight = keyJump = keyShoot = false;
			jumpTap = shootTap = false;
			paused = false;
			showAlgo = false;
			lastRank = 0;
			cameraX = 0;
			screen = SCREEN_LOGIN;      // the game starts with the login screen
			menuIndex = 0;
			selectIndex = 0;
			currentLevel = 0;
			frameCount = 0;
			clearRecorded = false;
			darkness = 0;
			darkHold = 0;
			shakeX = shakeY = 0;
			rng = gcnew System::Random();

			// level 1 is loaded now only as the moving background of the menus
			if (!StartLevel("level1.dat", 0))
				MessageBox::Show("Cannot open level1.dat");

			// The Windows timer is not exact (a 33 ms timer may fire after 31 or 47 ms),
			// so the real time is measured with a Stopwatch and the game is updated
			// in fixed steps of DT seconds (see GameTick).
			gameClock = System::Diagnostics::Stopwatch::StartNew();
			lastTime = 0;
			accumulator = 0;
			gameTimer = gcnew System::Windows::Forms::Timer();
			gameTimer->Interval = 15;
			gameTimer->Tick += gcnew EventHandler(this, &Form1::GameTick);
			gameTimer->Start();
		}

		// =====================================================
		// game loop
		// =====================================================
		// fixed time step: run UpdateGame once for every DT seconds of real time
		void GameTick(Object^ sender, EventArgs^ e)
		{
			double now = gameClock->Elapsed.TotalSeconds;
			accumulator += now - lastTime;
			lastTime = now;
			if (accumulator > 0.25) accumulator = 0.25;   // e.g. after dragging the window

			bool updated = false;
			while (accumulator >= DT) {
				UpdateGame();
				accumulator -= DT;
				updated = true;
			}
			if (updated) this->Invalidate();   // ask Windows to call Form1_Paint
		}

		void UpdateGame()
		{
			frameCount++;

			// menus: the map scrolls slowly behind them
			if (screen != SCREEN_GAME) {
				cameraX += 1.0f;
				if (cameraX > mapCols * TILE - SCREEN_W) cameraX = 0;
				return;
			}

			// game over or level clear: wait for a key (see Form1_KeyDown)
			if (level.state != STATE_PLAYING) {
				if (level.state == STATE_CLEAR && !clearRecorded) {
					clearRecorded = true;
					// best time, unlock the next level, carry the weapons, then save
					lastRank = RecordClear(&progress, currentLevel, level.levelTime, &weapons);
					char file[64];
					ToNative(saveFile, file, 64);
					SaveProgress(&progress, file);
					// the account's best time for the ranking
					UpdateBest(currentAccount, currentLevel, level.levelTime);
					SaveAccounts("accounts.dat");
					lastWorldRank = RankOf(currentAccount, currentLevel);
				}
				return;
			}
			if (paused) return;

			bool jump = keyJump || jumpTap;
			bool shoot = keyShoot || shootTap;
			jumpTap = shootTap = false;

			UpdatePlayer(&player, keyLeft, keyRight, jump);
			ClampPlayerToZone(&player);
			UpdateBullets(cameraX, SCREEN_W);              // move old bullets first,
			UpdateWeapon(&weapons, &player, shoot);        // then fire new ones, so a new
			UpdateEnemies(enemies, MAX_ENEMIES, &player);
			UpdateEnemyBullets(enemyBullets, MAX_ENEMY_BULLETS, &player, cameraX, SCREEN_W);
			BulletsHitEnemies(bullets, MAX_BULLETS, enemies, MAX_ENEMIES);   // bullet is checked where it starts
			EnemiesTouchPlayer(enemies, MAX_ENEMIES, &player);
			CheckPickups(&player);
			UpdateLevel(&player);
			UpdateCamera();
			UpdateHorror();
		}

		// =====================================================
		// horror effect: a Chaser attacking on screen turns the lights off
		// =====================================================
		bool OnScreen(Enemy* en)
		{
			return en->x + en->w > cameraX && en->x < cameraX + SCREEN_W;
		}

		void UpdateHorror()
		{
			bool ghostAttack = false;   // a Chaser waking up or leaping
			bool anyRush = false;       // anything charging or leaping (for the shake)
			for (int i = 0; i < MAX_ENEMIES; i++) {
				Enemy* en = &enemies[i];
				if (!en->alive || !OnScreen(en)) continue;
				bool attacking = en->state == E_WINDUP || en->state == E_DASH || en->state == E_LEAP;
				if (en->type == CHASER && attacking) ghostAttack = true;
				if (en->state == E_DASH || en->state == E_LEAP) anyRush = true;
			}

			if (ghostAttack) darkHold = DARK_HOLD;
			else if (darkHold > 0) darkHold -= DT;

			if (darkHold > 0) darkness += DARK_IN;
			else darkness -= DARK_OUT;
			if (darkness > DARK_MAX) darkness = DARK_MAX;
			if (darkness < 0) darkness = 0;

			shakeX = shakeY = 0;
			if (anyRush && darkness > 0.3f) {
				shakeX = rng->Next(-3, 4);
				shakeY = rng->Next(-3, 4);
			}
		}

		void UpdateCamera()
		{
			// normal: the player stays at 1/3 of the screen
			// battle zone: the screen moves to the zone and stays there
			float target = player.x - SCREEN_W / 3;
			if (level.activeZone >= 0)
				target = (float)(zones[level.activeZone].left * TILE);

			// cameraX belongs to this (managed) class, so a local copy is passed
			// to the map module with a pointer
			float cam = cameraX;
			MoveCamera(&cam, target, CAMERA_SPEED, SCREEN_W);
			cameraX = cam;
		}

		// =====================================================
		// screens
		// =====================================================
		String^ LevelFile(int n)
		{
			return String::Format("level{0}.dat", n + 1);
		}

		// a level can be played if it is unlocked and its file exists
		bool LevelReady(int n)
		{
			return progress.unlocked[n] && System::IO::File::Exists(LevelFile(n));
		}

		void StartGame(int n)
		{
			// start with the weapons carried at the start of this level
			const WeaponState* start = &progress.startWeapons[n];
			bool ok = (n == 0) ? StartLevel("level1.dat", start) : StartLevel("level2.dat", start);
			if (!ok) {
				MessageBox::Show(String::Format("Cannot open {0}", LevelFile(n)));
				return;
			}
			currentLevel = n;
			cameraX = 0;
			clearRecorded = false;
			lastWorldRank = 0;
			darkness = 0;
			darkHold = 0;
			keyLeft = keyRight = keyJump = keyShoot = false;
			jumpTap = shootTap = false;
			paused = false;
			screen = SCREEN_GAME;
		}

		void ChooseMenu(int i)
		{
			if (i == 0) screen = SCREEN_SELECT;
			if (i == 1) { screen = SCREEN_RANKING; rankingLevel = 0; }
			if (i == 2) screen = SCREEN_CONTROLS;
			if (i == 3) LogOut();
			if (i == 4) this->Close();
		}

		// =====================================================
		// accounts
		// =====================================================
		// names and passwords are plain ASCII, so a String^ can be copied char by char
		static void ToNative(String^ s, char* buf, int size)
		{
			int n = 0;
			for (int i = 0; i < s->Length && n < size - 1; i++) {
				wchar_t c = s[i];
				buf[n++] = (c < 128) ? (char)c : '?';
			}
			buf[n] = '\0';
		}

		int LastLoginField()
		{
			return (loginMode == 0) ? FIELD_PASS : FIELD_CONFIRM;
		}

		void NextLoginField(int step)
		{
			// order: name, password, (confirm,) button
			do {
				loginFocus = (loginFocus + step + 4) % 4;
			} while (loginMode == 0 && loginFocus == FIELD_CONFIRM);
		}

		void SetLoginMode(int mode)
		{
			loginMode = mode;
			inputPass = inputConfirm = "";
			loginMessage = "";
			if (loginFocus == FIELD_CONFIRM && mode == 0) loginFocus = FIELD_PASS;
		}

		String^ FieldText(int f)
		{
			if (f == FIELD_NAME) return inputName;
			if (f == FIELD_PASS) return inputPass;
			return inputConfirm;
		}

		void SubmitLogin()
		{
			char name[32], pass[32];
			ToNative(inputName, name, 32);
			ToNative(inputPass, pass, 32);
			loginError = true;

			if (loginMode == 0) {
				if (inputName->Length == 0 || inputPass->Length == 0) {
					loginMessage = "Please type your name and password.";
					return;
				}
				int idx = LogIn(name, pass);
				if (idx < 0) {
					loginMessage = "Wrong name or password.";
					inputPass = "";
					loginFocus = FIELD_PASS;
					return;
				}
				EnterAccount(idx);
				return;
			}

			// create a new account
			if (!inputPass->Equals(inputConfirm)) {
				loginMessage = "The two passwords are not the same.";
				inputConfirm = "";
				loginFocus = FIELD_CONFIRM;
				return;
			}
			int idx = -1;
			int result = CreateAccount(name, pass, &idx);
			switch (result) {
			case ACC_BAD_NAME:     loginMessage = "Name: 3-12 letters, digits or _";        loginFocus = FIELD_NAME; return;
			case ACC_NAME_TAKEN:   loginMessage = "This name is already taken.";            loginFocus = FIELD_NAME; return;
			case ACC_BAD_PASSWORD: loginMessage = "Password: 4-20 characters, no spaces";  loginFocus = FIELD_PASS; return;
			case ACC_FULL:         loginMessage = "Too many accounts on this computer.";                            return;
			}
			SaveAccounts("accounts.dat");
			EnterAccount(idx);
		}

		void EnterAccount(int idx)
		{
			currentAccount = idx;
			// every account has its own save file: unlocked levels, top 5 times, weapons
			saveFile = String::Format("save_{0}.dat", gcnew String(accounts[idx].name));
			char file[64];
			ToNative(saveFile, file, 64);
			LoadProgress(&progress, file);

			inputPass = inputConfirm = "";
			loginMessage = "";
			loginError = false;
			menuIndex = 0;
			selectIndex = 0;
			screen = SCREEN_TITLE;
		}

		void LogOut()
		{
			currentAccount = -1;
			ResetProgress(&progress);
			inputName = inputPass = inputConfirm = "";
			loginMode = 0;
			loginFocus = FIELD_NAME;
			loginMessage = "";
			screen = SCREEN_LOGIN;
		}

		// positions on the login screen
		System::Drawing::Rectangle LoginTabRect(int mode)
		{
			return System::Drawing::Rectangle(SCREEN_W / 2 - 200 + mode * 205, 125, 195, 36);
		}

		System::Drawing::Rectangle LoginFieldRect(int f)
		{
			return System::Drawing::Rectangle(SCREEN_W / 2 - 60, 185 + f * 52, 260, 34);
		}

		System::Drawing::Rectangle LoginButtonRect()
		{
			return System::Drawing::Rectangle(SCREEN_W / 2 - 100, (loginMode == 0) ? 295 : 347, 200, 42);
		}

		void ChooseLevel(int n)
		{
			if (LevelReady(n)) StartGame(n);
		}

		// position of the buttons on the title screen and the level cards
		System::Drawing::Rectangle MenuRect(int i)
		{
			return System::Drawing::Rectangle(SCREEN_W / 2 - 120, 185 + i * 52, 240, 42);
		}

		System::Drawing::Rectangle LevelRect(int n)
		{
			return System::Drawing::Rectangle(150 + n * 280, 130, 220, 220);
		}

		// =====================================================
		// keyboard and mouse
		// =====================================================
		void MenuKeyDown(Keys key)
		{
			if (screen == SCREEN_TITLE) {
				if (key == Keys::Up)    menuIndex = (menuIndex + MENU_COUNT - 1) % MENU_COUNT;
				if (key == Keys::Down)  menuIndex = (menuIndex + 1) % MENU_COUNT;
				if (key == Keys::Enter) ChooseMenu(menuIndex);
			}
			else if (screen == SCREEN_CONTROLS) {
				if (key == Keys::Enter || key == Keys::Escape) screen = SCREEN_TITLE;
			}
			else if (screen == SCREEN_LOGIN) {
				if (key == Keys::Up)   NextLoginField(-1);
				if (key == Keys::Down || key == Keys::Tab) NextLoginField(1);
				if (key == Keys::Left)  SetLoginMode(0);
				if (key == Keys::Right) SetLoginMode(1);
				if (key == Keys::Enter) {
					if (loginFocus == FIELD_BUTTON || loginFocus == LastLoginField()) SubmitLogin();
					else NextLoginField(1);
				}
			}
			else if (screen == SCREEN_RANKING) {
				if (key == Keys::Left || key == Keys::Right) rankingLevel = (rankingLevel + 1) % LEVEL_COUNT;
				if (key == Keys::Enter || key == Keys::Escape) screen = SCREEN_TITLE;
			}
			else if (screen == SCREEN_SELECT) {
				if (key == Keys::Left)   selectIndex = (selectIndex + LEVEL_COUNT - 1) % LEVEL_COUNT;
				if (key == Keys::Right)  selectIndex = (selectIndex + 1) % LEVEL_COUNT;
				if (key == Keys::Enter)  ChooseLevel(selectIndex);
				if (key == Keys::Escape) screen = SCREEN_TITLE;
			}
		}

		void Form1_KeyDown(Object^ sender, KeyEventArgs^ e)
		{
			if (screen != SCREEN_GAME) {
				MenuKeyDown(e->KeyCode);
				return;
			}

			// Esc: leave the level and go back to level select
			if (e->KeyCode == Keys::Escape) {
				screen = SCREEN_SELECT;
				selectIndex = currentLevel;
				paused = false;
				return;
			}

			// F1: show / hide the algorithm view
			if (e->KeyCode == Keys::F1) {
				showAlgo = !showAlgo;
				return;
			}

			// P: pause / continue
			if (e->KeyCode == Keys::P && level.state == STATE_PLAYING) {
				paused = !paused;
				keyLeft = keyRight = keyJump = keyShoot = false;
				return;
			}
			if (paused) return;

			// after game over: Enter = try again; after a clear: Enter = level select
			if (level.state != STATE_PLAYING) {
				if (e->KeyCode == Keys::Enter) {
					if (level.state == STATE_GAMEOVER) {
						StartGame(currentLevel);
					} else {
						screen = SCREEN_SELECT;
						selectIndex = (currentLevel + 1 < LEVEL_COUNT) ? currentLevel + 1 : currentLevel;
					}
				}
				return;
			}

			if (e->KeyCode == Keys::Left)  keyLeft = true;
			if (e->KeyCode == Keys::Right) keyRight = true;
			if (e->KeyCode == Keys::Space) { keyJump = true;  jumpTap = true; }
			if (e->KeyCode == Keys::Z)     { keyShoot = true; shootTap = true; }

			if (e->KeyCode == Keys::D1 || e->KeyCode == Keys::NumPad1) SelectWeapon(&weapons, PISTOL);
			if (e->KeyCode == Keys::D2 || e->KeyCode == Keys::NumPad2) SelectWeapon(&weapons, SHOTGUN);
			if (e->KeyCode == Keys::D3 || e->KeyCode == Keys::NumPad3) SelectWeapon(&weapons, MACHINE_GUN);
		}

		void Form1_KeyUp(Object^ sender, KeyEventArgs^ e)
		{
			if (e->KeyCode == Keys::Left)  keyLeft = false;
			if (e->KeyCode == Keys::Right) keyRight = false;
			if (e->KeyCode == Keys::Space) keyJump = false;
			if (e->KeyCode == Keys::Z)     keyShoot = false;
		}

		// the window lost focus (e.g. the user clicked another window):
		// KeyUp will not come, so release all keys and pause the game
		void Form1_Deactivate(Object^ sender, EventArgs^ e)
		{
			keyLeft = keyRight = keyJump = keyShoot = false;
			jumpTap = shootTap = false;
			if (screen == SCREEN_GAME && level.state == STATE_PLAYING) paused = true;
		}

		// typing on the login screen (KeyPress gives the character, not the key)
		void Form1_KeyPress(Object^ sender, KeyPressEventArgs^ e)
		{
			if (screen != SCREEN_LOGIN || loginFocus == FIELD_BUTTON) return;
			wchar_t c = e->KeyChar;
			String^ text = FieldText(loginFocus);
			if (c == L'\b') {                                   // Backspace
				if (text->Length > 0) text = text->Substring(0, text->Length - 1);
			} else if (c > L' ' && c <= L'~') {                  // visible ASCII, no spaces
				int limit = (loginFocus == FIELD_NAME) ? MAX_NAME : MAX_PASSWORD;
				if (text->Length < limit) text = String::Concat(text, gcnew String(c, 1));
			} else {
				return;
			}
			if (loginFocus == FIELD_NAME) inputName = text;
			else if (loginFocus == FIELD_PASS) inputPass = text;
			else inputConfirm = text;
			loginMessage = "";
			e->Handled = true;
		}

		void Form1_MouseMove(Object^ sender, MouseEventArgs^ e)
		{
			if (screen == SCREEN_TITLE)
				for (int i = 0; i < MENU_COUNT; i++) {
					System::Drawing::Rectangle r = MenuRect(i);
					if (r.Contains(e->X, e->Y)) menuIndex = i;
				}
			if (screen == SCREEN_SELECT)
				for (int n = 0; n < LEVEL_COUNT; n++) {
					System::Drawing::Rectangle r = LevelRect(n);
					if (r.Contains(e->X, e->Y)) selectIndex = n;
				}
		}

		void Form1_MouseClick(Object^ sender, MouseEventArgs^ e)
		{
			if (screen == SCREEN_TITLE) {
				for (int i = 0; i < MENU_COUNT; i++) {
					System::Drawing::Rectangle r = MenuRect(i);
					if (r.Contains(e->X, e->Y)) { ChooseMenu(i); return; }
				}
			}
			else if (screen == SCREEN_CONTROLS || screen == SCREEN_RANKING) {
				screen = SCREEN_TITLE;
			}
			else if (screen == SCREEN_LOGIN) {
				for (int m = 0; m < 2; m++) {
					System::Drawing::Rectangle r = LoginTabRect(m);
					if (r.Contains(e->X, e->Y)) { SetLoginMode(m); return; }
				}
				int fields = (loginMode == 0) ? 2 : 3;
				for (int f = 0; f < fields; f++) {
					System::Drawing::Rectangle r = LoginFieldRect(f);
					if (r.Contains(e->X, e->Y)) { loginFocus = f; return; }
				}
				System::Drawing::Rectangle b = LoginButtonRect();
				if (b.Contains(e->X, e->Y)) { loginFocus = FIELD_BUTTON; SubmitLogin(); }
			}
			else if (screen == SCREEN_SELECT) {
				for (int n = 0; n < LEVEL_COUNT; n++) {
					System::Drawing::Rectangle r = LevelRect(n);
					if (r.Contains(e->X, e->Y)) { ChooseLevel(n); return; }
				}
			}
		}

		// =====================================================
		// drawing
		// =====================================================
		void Form1_Paint(Object^ sender, PaintEventArgs^ e)
		{
			Graphics^ g = e->Graphics;
			g->TextRenderingHint = System::Drawing::Text::TextRenderingHint::AntiAlias;
			DrawMap(g);

			if (screen != SCREEN_GAME) {
				g->FillRectangle(darkBrush, 0, 0, SCREEN_W, SCREEN_H);
				if (screen == SCREEN_TITLE)    DrawTitle(g);
				if (screen == SCREEN_CONTROLS) DrawControls(g);
				if (screen == SCREEN_SELECT)   DrawLevelSelect(g);
				if (screen == SCREEN_LOGIN)    DrawLogin(g);
				if (screen == SCREEN_RANKING)  DrawRanking(g);
				return;
			}

			g->TranslateTransform((float)shakeX, (float)shakeY);   // screen shake
			DrawEnemies(g, true);  // Chasers: they hide in the dark as ghosts
			DrawPlayer(g);
			DrawDarkness(g);       // lights out, except around the player
			DrawBullets(g);        // bullets and the other enemies stay visible,
			DrawEnemyBullets(g);
			DrawEnemies(g, false); // so the darkness does not make the game harder
			DrawEnemyMarks(g);     // glowing eyes and "!" can be seen in the dark
			DrawAlgorithms(g);     // F1: BFS paths and lines of sight
			g->ResetTransform();
			DrawZoneWalls(g);
			DrawHUD(g);
			DrawOverlay(g);
		}

		void DrawMap(Graphics^ g)
		{
			int firstCol = (int)cameraX / TILE;
			int lastCol = firstCol + SCREEN_W / TILE + 1;

			for (int r = 0; r < MAP_ROWS; r++) {
				for (int c = firstCol; c <= lastCol && c < mapCols; c++) {
					int x = c * TILE - (int)cameraX;
					int y = r * TILE;
					switch (GetTile(r, c)) {
					case '#':   // ground
						g->FillRectangle(Brushes::SaddleBrown, x, y, TILE, TILE);
						g->DrawRectangle(Pens::Sienna, x, y, TILE - 1, TILE - 1);
						break;
					case '=':   // platform
						g->FillRectangle(Brushes::Peru, x, y, TILE, TILE);
						g->DrawRectangle(Pens::Maroon, x, y, TILE - 1, TILE - 1);
						break;
					case 'X':   // cracked block (2 hits left)
					case 'x':   // cracked block (1 hit left)
						g->FillRectangle(Brushes::SlateGray, x, y, TILE, TILE);
						g->DrawRectangle(Pens::DimGray, x, y, TILE - 1, TILE - 1);
						g->DrawLine(Pens::Black, x + 6, y + 4, x + 14, y + 14);
						g->DrawLine(Pens::Black, x + 14, y + 14, x + 10, y + 26);
						g->DrawLine(Pens::Black, x + 14, y + 14, x + 26, y + 18);
						if (GetTile(r, c) == 'x') {     // more cracks after one hit
							g->DrawLine(Pens::Black, x + 4, y + 28, x + 20, y + 22);
							g->DrawLine(Pens::Black, x + 20, y + 22, x + 28, y + 6);
						}
						break;
					case '^':   // spikes
						for (int k = 0; k < 2; k++) {
							int sx = x + k * 16;
							array<Point>^ tri = gcnew array<Point> {
								Point(sx, y + TILE), Point(sx + 8, y + 12), Point(sx + 16, y + TILE) };
							g->FillPolygon(Brushes::Silver, tri);
							g->DrawPolygon(Pens::DimGray, tri);
						}
						break;
					case 'S':   // shotgun chest
					case 'M':   // machine gun chest
						g->FillRectangle(Brushes::Chocolate, x + 4, y + 10, 24, 22);
						g->FillRectangle(Brushes::Gold, x + 13, y + 16, 6, 6);
						break;
					case 'H':   // health pack
						g->FillRectangle(Brushes::White, x + 6, y + 6, 20, 20);
						g->FillRectangle(Brushes::Red, x + 13, y + 9, 6, 14);
						g->FillRectangle(Brushes::Red, x + 9, y + 13, 14, 6);
						break;
					case 'A':   // ammo box
						g->FillRectangle(Brushes::DarkOliveGreen, x + 4, y + 12, 24, 20);
						g->FillRectangle(Brushes::Gold, x + 8, y + 16, 4, 10);
						g->FillRectangle(Brushes::Gold, x + 14, y + 16, 4, 10);
						g->FillRectangle(Brushes::Gold, x + 20, y + 16, 4, 10);
						break;
					case '|':   // flag pole
						g->FillRectangle(Brushes::DimGray, x + 14, y, 4, TILE);
						break;
					case 'F':   // flag
						g->FillRectangle(Brushes::DimGray, x + 14, y, 4, TILE);
						g->FillRectangle(Brushes::LimeGreen, x + 18, y + 2, 20, 14);
						break;
					}
				}
			}
		}

		void DrawBullets(Graphics^ g)
		{
			for (int i = 0; i < MAX_BULLETS; i++) {
				if (!bullets[i].active) continue;
				int x = (int)(bullets[i].x - cameraX);
				int y = (int)bullets[i].y;
				g->FillEllipse(Brushes::Gold, x, y, BULLET_SIZE, BULLET_SIZE);
				g->DrawEllipse(Pens::DarkGoldenrod, x, y, BULLET_SIZE, BULLET_SIZE);
			}
		}

		// chasers = true: draw only Chasers; false: draw all other enemies
		void DrawEnemies(Graphics^ g, bool chasers)
		{
			for (int i = 0; i < MAX_ENEMIES; i++) {
				Enemy* en = &enemies[i];
				if (!en->alive) continue;
				if ((en->type == CHASER) != chasers) continue;
				int x = (int)(en->x - cameraX);
				int y = (int)en->y;

				if (en->type == CHASER && darkness > 0.3f) {   // in the dark a Chaser becomes a ghost
					DrawGhost(g, en, i);
					continue;
				}

				if (en->type == BOSS) { DrawBoss(g, en); continue; }

				Brush^ body = Brushes::Crimson;                          // Patroller
				if (en->type == CHASER)  body = Brushes::MediumPurple;
				if (en->type == SHOOTER) body = Brushes::ForestGreen;
				if (en->state == E_SLEEP)  body = Brushes::DarkSlateBlue;   // hiding
				if (en->state == E_DASH || en->state == E_LEAP) body = Brushes::OrangeRed;
				if (en->state == E_WINDUP && (frameCount / 3) % 2 == 0) body = Brushes::Orange;
				if (en->hitFlash > 0) body = Brushes::White;
				g->FillRectangle(body, x, y, en->w, en->h);
				g->DrawRectangle(Pens::Black, x, y, en->w - 1, en->h - 1);

				int eyeX = (en->dir > 0) ? x + en->w - 10 : x + 4;
				if (en->state == E_SLEEP)
					g->FillRectangle(Brushes::Black, eyeX, y + 9, 6, 2);          // closed eye
				else
					g->FillRectangle(Brushes::Yellow, eyeX, y + 6, 6, 6);

				if (en->type == SHOOTER) {                               // gun barrel
					int bx = (en->dir > 0) ? x + en->w : x - 12;
					g->FillRectangle(Brushes::Black, bx, y + 8, 12, 5);
				}

				// HP bar
				g->FillRectangle(Brushes::DarkRed, x, y - 6, en->w, 4);
				g->FillRectangle(Brushes::Lime, x, y - 6, en->w * en->hp / en->maxHp, 4);
			}
		}

		void DrawBoss(Graphics^ g, Enemy* en)
		{
			int x = (int)(en->x - cameraX);
			int y = (int)en->y;
			int w = en->w;
			bool phase2 = en->hp <= BOSS_PHASE2_HP;

			Brush^ body = phase2 ? Brushes::DarkRed : Brushes::DarkSlateGray;
			if (en->state == E_WINDUP && (frameCount / 3) % 2 == 0) body = Brushes::Orange;
			if (en->state == E_DASH) body = Brushes::OrangeRed;
			if (en->hitFlash > 0) body = Brushes::White;

			// shadow on the floor: smaller when the boss floats higher
			float height = (BOSS_LOW_Y - en->y) / (BOSS_LOW_Y - BOSS_HIGH_Y);   // 0 = floor, 1 = top
			int shadowW = (int)(w * (1.0f - 0.5f * height));
			g->FillEllipse(darkBrush, x + (w - shadowW) / 2, 13 * TILE - 5, shadowW, 10);

			// horns
			array<Point>^ hornL = gcnew array<Point> { Point(x + 4, y), Point(x + 10, y - 16), Point(x + 18, y) };
			array<Point>^ hornR = gcnew array<Point> { Point(x + w - 18, y), Point(x + w - 10, y - 16), Point(x + w - 4, y) };
			g->FillPolygon(Brushes::Ivory, hornL);
			g->FillPolygon(Brushes::Ivory, hornR);

			g->FillRectangle(body, x, y, w, w);
			g->DrawRectangle(Pens::Black, x, y, w - 1, w - 1);

			// eyes look at the player
			int look = (en->dir > 0) ? 4 : -4;
			Brush^ eye = phase2 ? Brushes::Red : Brushes::Yellow;
			g->FillEllipse(eye, x + 12 + look, y + 12, 10, 10);
			g->FillEllipse(eye, x + w - 22 + look, y + 12, 10, 10);

			// mouth glows before the 3-bullet fan
			Brush^ mouth = (en->fireTimer < BOSS_FIRE_WINDUP) ? Brushes::Orange : Brushes::Black;
			g->FillRectangle(mouth, x + 14, y + 34, w - 28, 8);
		}

		void DrawEnemyBullets(Graphics^ g)
		{
			for (int i = 0; i < MAX_ENEMY_BULLETS; i++) {
				if (!enemyBullets[i].active) continue;
				int x = (int)(enemyBullets[i].x - cameraX);
				int y = (int)enemyBullets[i].y;
				g->FillEllipse(Brushes::Magenta, x - 2, y - 2, ENEMY_BULLET_SIZE + 4, ENEMY_BULLET_SIZE + 4);
				g->FillEllipse(Brushes::White, x + 1, y + 1, ENEMY_BULLET_SIZE - 2, ENEMY_BULLET_SIZE - 2);
			}
		}

		// a ghost: round head, wavy tail, hollow eyes, floating up and down
		void DrawGhost(Graphics^ g, Enemy* en, int index)
		{
			int bob = (int)(3 * Math::Sin(frameCount * 0.25 + index));
			int x = (int)(en->x - cameraX) - 4;
			int y = (int)en->y - 8 + bob;
			int w = en->w + 8;
			int h = en->h + 8;

			int alpha = (en->hitFlash > 0) ? 255 : 170 + rng->Next(0, 40);   // flickers
			SolidBrush^ ghost = gcnew SolidBrush(Color::FromArgb(alpha, 225, 230, 255));

			g->FillEllipse(ghost, x, y, w, w);                          // head
			g->FillRectangle(ghost, x, y + w / 2, w, h - w / 2 - 6);    // body
			int tailY = y + h - 6;
			int wave = (frameCount / 4) % 2 * 3;                        // tail wiggles
			for (int k = 0; k < 3; k++) {                               // wavy tail
				int tx = x + k * w / 3;
				array<Point>^ tail = gcnew array<Point> {
					Point(tx, tailY), Point(tx + w / 6, tailY + 8 + wave), Point(tx + w / 3, tailY) };
				g->FillPolygon(ghost, tail);
			}
			// hollow eyes and an open mouth
			g->FillEllipse(Brushes::Black, x + w / 2 - 10, y + 8, 7, 10);
			g->FillEllipse(Brushes::Black, x + w / 2 + 3, y + 8, 7, 10);
			g->FillEllipse(Brushes::Black, x + w / 2 - 4, y + 22, 8, 10 + wave);
			delete ghost;
		}

		// darkness with an irregular, flickering hole of light around the player
		void DrawDarkness(Graphics^ g)
		{
			float shown = darkness;
			if (shown < 0.01f) return;
			// while the lights are going out or coming back they flicker
			if (shown < DARK_MAX - 0.05f && rng->Next(0, 3) == 0) shown *= 0.3f;

			float cx = player.x - cameraX + PLAYER_W / 2;
			float cy = player.y + PLAYER_H / 2;
			float lamp = (rng->Next(0, 25) == 0) ? 0.6f : 1.0f;   // the lamp sometimes dims
			int alpha = (int)(shown * 255 / 3);

			// cast rays from the player (DDA): the light stops at walls and platforms,
			// so they throw real shadows
			float wx = player.x + PLAYER_W / 2;   // world position of the player
			float wy = player.y + PLAYER_H / 2;
			array<float>^ rayLen = gcnew array<float>(LIGHT_POINTS);
			for (int i = 0; i < LIGHT_POINTS; i++) {
				double a = i * 2 * Math::PI / LIGHT_POINTS;
				rayLen[i] = RayDistance(wx, wy, (float)Math::Cos(a), (float)Math::Sin(a), 160.0f) + 6;
			}

			// three layers: dark outside, softer near the edge of the light
			for (int layer = 0; layer < 3; layer++) {
				float baseR = (65 + layer * 30) * lamp;
				array<PointF>^ pts = gcnew array<PointF>(LIGHT_POINTS);
				for (int i = 0; i < LIGHT_POINTS; i++) {
					double a = i * 2 * Math::PI / LIGHT_POINTS;
					double wobble = 0.85 + 0.12 * Math::Sin(a * 3 + frameCount * 0.2)
						+ 0.08 * rng->NextDouble();
					float r = (float)(baseR * wobble);
					if (r > rayLen[i]) r = rayLen[i];   // blocked by a wall
					pts[i] = PointF(cx + r * (float)Math::Cos(a), cy + r * (float)Math::Sin(a));
				}
				System::Drawing::Drawing2D::GraphicsPath^ path = gcnew System::Drawing::Drawing2D::GraphicsPath();
				path->FillMode = System::Drawing::Drawing2D::FillMode::Alternate;   // rectangle minus the light
				path->AddRectangle(System::Drawing::RectangleF(-10, -10, SCREEN_W + 20.0f, SCREEN_H + 20.0f));
				path->AddPolygon(pts);
				SolidBrush^ shade = gcnew SolidBrush(Color::FromArgb(alpha, 0, 0, 10));
				g->FillPath(shade, path);
				delete shade;
				delete path;
			}
		}

		// drawn on top of the darkness: red eyes of ghosts and the "!" warning
		void DrawEnemyMarks(Graphics^ g)
		{
			for (int i = 0; i < MAX_ENEMIES; i++) {
				Enemy* en = &enemies[i];
				if (!en->alive) continue;
				int x = (int)(en->x - cameraX);
				int y = (int)en->y;

				if (en->type == CHASER && darkness > 0.3f) {
					int bob = (int)(3 * Math::Sin(frameCount * 0.25 + i));
					int w = en->w + 8;
					int ex = x - 4 + w / 2;
					int ey = y - 8 + bob + 10;
					SolidBrush^ glow = gcnew SolidBrush(Color::FromArgb(90, 255, 0, 0));
					g->FillEllipse(glow, ex - 14, ey - 4, 13, 13);
					g->FillEllipse(glow, ex + 1, ey - 4, 13, 13);
					g->FillEllipse(Brushes::Red, ex - 10, ey, 5, 5);
					g->FillEllipse(Brushes::Red, ex + 5, ey, 5, 5);
					delete glow;
				}

				// warning before an attack
				if (en->state == E_WINDUP)
					DrawText(g, "!", bigFont, Brushes::Yellow, (float)x + 4, (float)y - 50);
			}
		}

		// F1 algorithm view: the path each Chaser found with BFS (cyan),
		// and the line of sight of each Shooter (green = can see, red = blocked)
		void DrawAlgorithms(Graphics^ g)
		{
			if (!showAlgo) return;
			float px = player.x + PLAYER_W / 2;
			float py = player.y + PLAYER_H / 2;

			for (int i = 0; i < MAX_ENEMIES; i++) {
				Enemy* en = &enemies[i];
				if (!en->alive) continue;
				float ex = en->x + en->w / 2;
				float ey = en->y + en->h / 2;

				if (en->type == CHASER && en->pathLen > 0) {
					float lx = ex - cameraX, ly = ey;
					for (int k = 0; k < en->pathLen; k++) {
						float qx = en->pathCol[k] * TILE + TILE / 2 - cameraX;
						float qy = (float)(en->pathRow[k] * TILE + TILE / 2);
						g->DrawLine(pathPen, lx, ly, qx, qy);
						g->FillEllipse(Brushes::Cyan, qx - 4, qy - 4, 8.0f, 8.0f);
						lx = qx;
						ly = qy;
					}
					DrawText(g, String::Format("BFS {0}", en->pathLen), hudFont, Brushes::Cyan, ex - cameraX - 20, ey - 45);
				}

				if (en->type == SHOOTER && Math::Abs(px - ex) < SHOOT_RANGE) {
					float sx = ex, sy = en->y + 10;
					float dx = px - sx, dy = py - sy;
					float len = (float)Math::Sqrt(dx * dx + dy * dy);
					if (len < 1) continue;
					if (en->canSee) {
						g->DrawLine(seePen, sx - cameraX, sy, px - cameraX, py);
					} else {
						// draw the ray up to the tile that blocks it
						float hit = RayDistance(sx, sy, dx / len, dy / len, len);
						float hx = sx + dx / len * hit - cameraX;
						float hy = sy + dy / len * hit;
						g->DrawLine(blockedPen, sx - cameraX, sy, hx, hy);
						g->DrawLine(Pens::Red, hx - 5, hy - 5, hx + 5, hy + 5);
						g->DrawLine(Pens::Red, hx - 5, hy + 5, hx + 5, hy - 5);
					}
				}
			}
			DrawText(g, "F1 ALGORITHM VIEW   cyan: BFS path   green/red: line of sight (DDA)",
				hudFont, Brushes::Cyan, 10, (float)SCREEN_H - 58);
		}

		// =====================================================
		// player pictures
		// =====================================================
		// load sprites\name; nullptr if the file is missing or broken
		Bitmap^ LoadSprite(String^ name)
		{
			String^ path = System::IO::Path::Combine("sprites", name);
			if (!System::IO::File::Exists(path)) return nullptr;
			Bitmap^ b = nullptr;
			try {
				Bitmap^ fromFile = gcnew Bitmap(path);
				b = gcnew Bitmap(fromFile);   // copy it, so the file is not kept locked
				delete fromFile;
			}
			catch (Exception^) {
				return nullptr;
			}
			// a picture without transparency (e.g. drawn in Paint):
			// the color of the top-left pixel becomes transparent
			Color corner = b->GetPixel(0, 0);
			if (corner.A == 255) b->MakeTransparent(corner);
			return b;
		}

		Bitmap^ Mirror(Bitmap^ b)
		{
			if (b == nullptr) return nullptr;
			Bitmap^ m = gcnew Bitmap(b);
			m->RotateFlip(RotateFlipType::RotateNoneFlipX);
			return m;
		}

		void LoadPlayerSprites()
		{
			idleRight = LoadSprite("player_idle.png");
			jumpRight = LoadSprite("player_jump.png");
			runRight = gcnew array<Bitmap^>(MAX_RUN_FRAMES);
			runLeft = gcnew array<Bitmap^>(MAX_RUN_FRAMES);
			runCount = 0;
			for (int i = 1; i <= MAX_RUN_FRAMES; i++) {
				Bitmap^ b = LoadSprite(String::Format("player_run{0}.png", i));
				if (b != nullptr) runRight[runCount++] = b;
			}
			// missing pictures borrow another one
			if (idleRight == nullptr && runCount > 0) idleRight = runRight[0];
			if (jumpRight == nullptr) jumpRight = idleRight;

			idleLeft = Mirror(idleRight);
			jumpLeft = Mirror(jumpRight);
			for (int i = 0; i < runCount; i++) runLeft[i] = Mirror(runRight[i]);

			array<String^>^ gunFiles = gcnew array<String^> { "gun_pistol.png", "gun_shotgun.png", "gun_mg.png" };
			gunRight = gcnew array<Bitmap^>(WEAPON_COUNT);
			gunLeft = gcnew array<Bitmap^>(WEAPON_COUNT);
			for (int i = 0; i < WEAPON_COUNT; i++) {
				gunRight[i] = LoadSprite(gunFiles[i]);
				gunLeft[i] = Mirror(gunRight[i]);
			}
		}

		// which picture to show now: jumping, running (4 frames) or standing
		Bitmap^ PlayerFrame()
		{
			bool right = (player.facing == 1);
			if (!player.onGround) return right ? jumpRight : jumpLeft;
			if (player.vx != 0 && runCount > 0) {
				int k = (frameCount / 4) % runCount;    // a new frame every 4 updates
				return right ? runRight[k] : runLeft[k];
			}
			return right ? idleRight : idleLeft;
		}

		void DrawPlayer(Graphics^ g)
		{
			// flash while invincible
			if (player.invincible > 0 && ((int)(player.invincible * 10)) % 2 == 0)
				return;

			int x = (int)(player.x - cameraX);
			int y = (int)player.y;
			bool right = (player.facing == 1);

			Bitmap^ img = PlayerFrame();
			if (img == nullptr) {
				DrawPlayerShapes(g, x, y);   // no pictures: the old drawing
				return;
			}

			// the 32 x 32 picture is centered on the 24 x 30 hit box, feet at the bottom
			int sx = x + (PLAYER_W - SPRITE_SIZE) / 2;
			int sy = y + PLAYER_H - SPRITE_SIZE;
			// small pixel art stays sharp; bigger pictures are scaled down smoothly
			g->InterpolationMode = (img->Width <= SPRITE_SIZE)
				? System::Drawing::Drawing2D::InterpolationMode::NearestNeighbor
				: System::Drawing::Drawing2D::InterpolationMode::HighQualityBicubic;
			g->PixelOffsetMode = System::Drawing::Drawing2D::PixelOffsetMode::Half;

			// gun first, so the hand is drawn over its grip
			Bitmap^ gun = right ? gunRight[weapons.current] : gunLeft[weapons.current];
			if (gun != nullptr) {
				int gx = right ? sx + HAND_X : sx + SPRITE_SIZE - HAND_X - gun->Width;
				g->DrawImage(gun, gx, sy + HAND_Y - gun->Height / 2, gun->Width, gun->Height);
			}
			g->DrawImage(img, sx, sy, SPRITE_SIZE, SPRITE_SIZE);
			if (gun == nullptr) DrawGunShape(g, x, y);

			g->InterpolationMode = System::Drawing::Drawing2D::InterpolationMode::Default;
			g->PixelOffsetMode = System::Drawing::Drawing2D::PixelOffsetMode::Default;
		}

		// the old drawing, used when there are no pictures
		void DrawPlayerShapes(Graphics^ g, int x, int y)
		{
			g->FillRectangle(Brushes::RoyalBlue, x, y, PLAYER_W, PLAYER_H);       // body
			g->FillRectangle(Brushes::PeachPuff, x + 3, y + 2, PLAYER_W - 6, 10);  // face
			int eyeX = (player.facing == 1) ? x + PLAYER_W - 9 : x + 5;
			g->FillRectangle(Brushes::Black, eyeX, y + 5, 3, 3);                 // eye
			DrawGunShape(g, x, y);
		}

		void DrawGunShape(Graphics^ g, int x, int y)
		{
			int gunLen = (weapons.current == PISTOL) ? 10 : 16;
			int gunX = (player.facing == 1) ? x + PLAYER_W : x - gunLen;
			Brush^ gunColor = Brushes::DimGray;
			if (weapons.current == SHOTGUN) gunColor = Brushes::SaddleBrown;
			if (weapons.current == MACHINE_GUN) gunColor = Brushes::Black;
			g->FillRectangle(gunColor, gunX, y + 15, gunLen, 5);                 // gun
		}

		void DrawZoneWalls(Graphics^ g)
		{
			if (level.activeZone < 0) return;
			Zone* z = &zones[level.activeZone];
			int leftX = (int)(z->left * TILE - cameraX);
			int rightX = (int)((z->right + 1) * TILE - cameraX);
			g->FillRectangle(zoneBrush, leftX, 0, 6, SCREEN_H);
			g->FillRectangle(zoneBrush, rightX - 6, 0, 6, SCREEN_H);
		}

		// text with a black shadow so it can be read on any background
		void DrawText(Graphics^ g, String^ text, System::Drawing::Font^ font, Brush^ brush, float x, float y)
		{
			g->DrawString(text, font, Brushes::Black, x + 2, y + 2);
			g->DrawString(text, font, brush, x, y);
		}

		void DrawCenterText(Graphics^ g, String^ text, System::Drawing::Font^ font, Brush^ brush, float y)
		{
			SizeF size = g->MeasureString(text, font);
			DrawText(g, text, font, brush, (SCREEN_W - size.Width) / 2, y);
		}

		void DrawHUD(Graphics^ g)
		{
			// level time
			DrawText(g, String::Format("TIME {0:F1}", level.levelTime), hudFont, Brushes::White, (float)SCREEN_W - 110, 10);

			// HP: 5 boxes, red = HP left
			for (int i = 0; i < MAX_HP; i++) {
				Brush^ b = (i < player.hp) ? Brushes::Red : Brushes::DimGray;
				g->FillRectangle(b, 10 + i * 24, 10, 20, 20);
				g->DrawRectangle(Pens::Black, 10 + i * 24, 10, 20, 20);
			}

			// weapons: the current one is yellow, ones not owned are hidden
			float wx = 150;
			for (int i = 0; i < WEAPON_COUNT; i++) {
				if (!weapons.owned[i]) continue;
				String^ ammo = "-";
				if (weapons.ammo[i] >= 0) ammo = String::Format("{0}", weapons.ammo[i]);
				String^ text = String::Format("[{0}] {1} {2}", i + 1, weaponNames[i], ammo);
				Brush^ b = (i == weapons.current) ? Brushes::Yellow : Brushes::White;
				DrawText(g, text, hudFont, b, wx, 10);
				wx += g->MeasureString(text, hudFont).Width + 15;
			}

			// battle zone timer
			if (level.activeZone >= 0) {
				Zone* z = &zones[level.activeZone];
				String^ text = String::Format("BATTLE  wave {0}/{1}   {2:F1} s  (target {3} s)",
					level.wave + 1, z->waveCount, level.zoneTime, z->target);
				Brush^ b = (level.zoneTime <= z->target) ? Brushes::White : Brushes::Orange;
				DrawCenterText(g, text, hudFont, b, 45);
			}

			// boss HP bar
			Enemy* boss = FindBoss(enemies, MAX_ENEMIES);
			if (boss != 0 && boss->zone == level.activeZone) {
				int barW = 400;
				int bx = (SCREEN_W - barW) / 2;
				g->FillRectangle(Brushes::Black, bx - 2, 448, barW + 4, 18);
				g->FillRectangle(Brushes::DarkRed, bx, 450, barW, 14);
				Brush^ hpColor = (boss->hp <= BOSS_PHASE2_HP) ? Brushes::OrangeRed : Brushes::Gold;
				g->FillRectangle(hpColor, bx, 450, barW * boss->hp / boss->maxHp, 14);
				DrawText(g, "BOSS", hudFont, Brushes::White, (float)bx - 55, 446);
			}

			// result of the last battle zone
			if (level.messageTimer > 0) {
				String^ reward = "No reward";
				if (level.lastReward == 2) reward = "HP +2, ammo refilled";
				if (level.lastReward == 1) reward = "HP +1";
				DrawCenterText(g, String::Format("ZONE CLEAR  {0:F1} s", level.lastClearTime), bigFont, Brushes::Yellow, 120);
				DrawCenterText(g, reward, hudFont, Brushes::White, 170);
			}
		}

		void DrawOverlay(Graphics^ g)
		{
			if (level.state == STATE_PLAYING && paused) {
				g->FillRectangle(darkBrush, 0, 0, SCREEN_W, SCREEN_H);
				DrawCenterText(g, "PAUSED", bigFont, Brushes::White, 170);
				DrawCenterText(g, "P: continue     Esc: level select", hudFont, Brushes::White, 230);
				return;
			}
			if (level.state == STATE_PLAYING) return;
			g->FillRectangle(darkBrush, 0, 0, SCREEN_W, SCREEN_H);
			if (level.state == STATE_GAMEOVER) {
				DrawCenterText(g, "GAME OVER", bigFont, Brushes::Red, 170);
				DrawCenterText(g, "Enter: try again     Esc: level select", hudFont, Brushes::White, 250);
				return;
			}

			if (currentLevel == LEVEL_COUNT - 1)
				DrawCenterText(g, "GAME CLEAR!", bigFont, Brushes::Yellow, 90);
			else
				DrawCenterText(g, String::Format("LEVEL {0} CLEAR", currentLevel + 1), bigFont, Brushes::Yellow, 90);
			DrawCenterText(g, String::Format("Time {0:F1} s", level.levelTime), hudFont, Brushes::White, 145);
			if (lastRank == 1)
				DrawCenterText(g, "NEW RECORD!", hudFont, Brushes::Gold, 170);
			else if (lastRank > 1)
				DrawCenterText(g, String::Format("Rank {0}", lastRank), hudFont, Brushes::Gold, 170);

			// leaderboard (kept sorted with insertion sort)
			DrawCenterText(g, "YOUR TOP 5", hudFont, Brushes::LightGray, 210);
			for (int k = 0; k < TOP_TIMES; k++) {
				float t = progress.times[currentLevel][k];
				String^ line = (t > 0) ? String::Format("{0}.   {1:F1} s", k + 1, t)
				                       : String::Format("{0}.   ---", k + 1);
				Brush^ b = (k + 1 == lastRank) ? Brushes::Yellow : Brushes::White;
				DrawCenterText(g, line, hudFont, b, 235.0f + k * 24);
			}

			// rank among all accounts on this computer
			int players = 0;
			for (int i = 0; i < accountCount; i++)
				if (accounts[i].best[currentLevel] > 0) players++;
			if (lastWorldRank > 0)
				DrawCenterText(g, String::Format("Ranking: {0} of {1} players", lastWorldRank, players),
					hudFont, Brushes::Gold, 362);
			DrawCenterText(g, "Enter: level select", hudFont, Brushes::White, 400);
		}

		// =====================================================
		// menu screens
		// =====================================================
		void DrawButton(Graphics^ g, System::Drawing::Rectangle r, String^ text, bool selected)
		{
			if (selected) {
				g->FillRectangle(Brushes::Gold, r);
				g->DrawRectangle(Pens::White, r);
			} else {
				g->FillRectangle(darkBrush, r);
				g->DrawRectangle(Pens::Gray, r);
			}
			SizeF size = g->MeasureString(text, hudFont);
			Brush^ b = selected ? Brushes::Black : Brushes::White;
			g->DrawString(text, hudFont, b,
				r.X + (r.Width - size.Width) / 2, r.Y + (r.Height - size.Height) / 2);
		}

		void DrawTitle(Graphics^ g)
		{
			DrawCenterText(g, "BLAST RUNNER", titleFont, Brushes::Gold, 60);
			DrawCenterText(g, "A Run-and-Gun Platformer", hudFont, Brushes::White, 140);
			if (currentAccount >= 0)
				DrawText(g, String::Format("Player: {0}", gcnew String(accounts[currentAccount].name)),
					hudFont, Brushes::Yellow, 10, 10);

			for (int i = 0; i < MENU_COUNT; i++)
				DrawButton(g, MenuRect(i), menuNames[i], i == menuIndex);

			if ((frameCount / 15) % 2 == 0)   // blink about twice a second
				DrawCenterText(g, "Up/Down: choose    Enter or click: select", hudFont, Brushes::LightGray, 448);
		}

		void DrawLogin(Graphics^ g)
		{
			DrawCenterText(g, "BLAST RUNNER", titleFont, Brushes::Gold, 30);
			DrawButton(g, LoginTabRect(0), "LOG IN", loginMode == 0);
			DrawButton(g, LoginTabRect(1), "CREATE ACCOUNT", loginMode == 1);

			array<String^>^ labels = gcnew array<String^> { "NAME", "PASSWORD", "CONFIRM" };
			int fields = (loginMode == 0) ? 2 : 3;
			for (int f = 0; f < fields; f++) {
				System::Drawing::Rectangle r = LoginFieldRect(f);
				DrawText(g, labels[f], hudFont, Brushes::White, (float)r.X - 140, (float)r.Y + 7);
				g->FillRectangle(Brushes::White, r);
				g->DrawRectangle((f == loginFocus) ? goldPen : Pens::Gray, r);
				// the password is shown as *****
				String^ shown = (f == FIELD_NAME) ? inputName : gcnew String(L'*', FieldText(f)->Length);
				if (f == loginFocus && (frameCount / 15) % 2 == 0) shown = String::Concat(shown, "|");
				g->DrawString(shown, hudFont, Brushes::Black, (float)r.X + 8, (float)r.Y + 7);
			}
			DrawButton(g, LoginButtonRect(), (loginMode == 0) ? "LOG IN" : "CREATE", loginFocus == FIELD_BUTTON);

			if (loginMessage->Length > 0)
				DrawCenterText(g, loginMessage, hudFont, loginError ? Brushes::OrangeRed : Brushes::LightGreen, 405);
			DrawCenterText(g, "Up/Down: field   Left/Right: log in / create   Enter: OK",
				hudFont, Brushes::LightGray, 448);
		}

		void DrawRanking(Graphics^ g)
		{
			DrawCenterText(g, "RANKING", bigFont, Brushes::Gold, 25);
			DrawCenterText(g, String::Format("<   LEVEL {0}   >", rankingLevel + 1), hudFont, Brushes::White, 80);

			// best time of every account, sorted with insertion sort (account.cpp)
			int order[RANK_ROWS];
			int n = BuildRanking(rankingLevel, order, RANK_ROWS);
			if (n == 0)
				DrawCenterText(g, "No times yet. Be the first!", hudFont, Brushes::LightGray, 200);
			for (int k = 0; k < n; k++) {
				Account* a = &accounts[order[k]];
				float y = 118.0f + k * 28;
				Brush^ b = (order[k] == currentAccount) ? Brushes::Yellow : Brushes::White;
				DrawText(g, String::Format("{0}.", k + 1), hudFont, b, 240, y);
				DrawText(g, gcnew String(a->name), hudFont, b, 290, y);
				DrawText(g, String::Format("{0:F1} s", a->best[rankingLevel]), hudFont, b, 480, y);
			}

			int mine = RankOf(currentAccount, rankingLevel);
			if (mine > 0)
				DrawCenterText(g, String::Format("Your rank: {0}   ({1:F1} s)", mine,
					accounts[currentAccount].best[rankingLevel]), hudFont, Brushes::Yellow, 405);
			else
				DrawCenterText(g, "You have not cleared this level yet.", hudFont, Brushes::LightGray, 405);
			DrawCenterText(g, "Left/Right: level     Esc or click: back", hudFont, Brushes::LightGray, 448);
		}

		void DrawControls(Graphics^ g)
		{
			DrawCenterText(g, "CONTROLS", bigFont, Brushes::Gold, 50);
			array<String^>^ lines = gcnew array<String^> {
				"Left / Right      move",
				"Space             jump",
				"Z (hold)          shoot",
				"1 / 2 / 3         pistol / shotgun / machine gun",
				"P                 pause",
				"F1                algorithm view (BFS path, line of sight)",
				"Esc               back to level select",
				"Watch out: an orange enemy with ! is about to attack.",
				"Cracked blocks break when you shoot them.",
				"Battle zone: the screen locks until all enemies are defeated.",
				"Win fast for a reward: HP +2 and ammo, or HP +1."
			};
			for (int i = 0; i < lines->Length; i++)
				DrawText(g, lines[i], hudFont, Brushes::White, 120, 110 + i * 27.0f);
			DrawCenterText(g, "Enter / Esc / click: back", hudFont, Brushes::LightGray, 435);
		}

		void DrawLevelSelect(Graphics^ g)
		{
			DrawCenterText(g, "SELECT LEVEL", bigFont, Brushes::Gold, 50);

			for (int n = 0; n < LEVEL_COUNT; n++) {
				System::Drawing::Rectangle r = LevelRect(n);
				bool selected = (n == selectIndex);
				bool ready = LevelReady(n);

				g->FillRectangle(ready ? Brushes::SteelBlue : Brushes::DimGray, r);
				g->DrawRectangle(selected ? goldPen : Pens::Black, r);

				float cx = (float)(r.X + r.Width / 2);
				CenterAt(g, String::Format("LEVEL {0}", n + 1), bigFont, Brushes::White, cx, (float)r.Y + 25);
				CenterAt(g, levelNames[n], hudFont, Brushes::White, cx, (float)r.Y + 85);

				String^ status;
				if (!progress.unlocked[n])
					status = "LOCKED";
				else if (!ready)
					status = "COMING SOON";
				else if (progress.times[n][0] > 0)
					status = String::Format("Best {0:F1} s", progress.times[n][0]);
				else
					status = "Not cleared";
				CenterAt(g, status, hudFont, ready ? Brushes::Yellow : Brushes::LightGray, cx, (float)r.Y + 160);

				// weapons the player will start this level with
				if (ready) {
					String^ list = "Pistol";
					if (progress.startWeapons[n].owned[SHOTGUN])     list = String::Format("{0} + Shotgun", list);
					if (progress.startWeapons[n].owned[MACHINE_GUN]) list = String::Format("{0} + MG", list);
					CenterAt(g, list, hudFont, Brushes::White, cx, (float)r.Y + 125);
				}
			}

			DrawCenterText(g, "Left/Right: choose    Enter or click: play    Esc: back", hudFont, Brushes::LightGray, 400);
		}

		// draw text centered on x
		void CenterAt(Graphics^ g, String^ text, System::Drawing::Font^ font, Brush^ brush, float cx, float y)
		{
			SizeF size = g->MeasureString(text, font);
			DrawText(g, text, font, brush, cx - size.Width / 2, y);
		}
	};
}
