// Kernel Quest - contenu du jeu
#include "KQDatabase.h"

const FKQDatabase& FKQDatabase::Get()
{
	static FKQDatabase Instance;
	return Instance;
}

FKQDatabase::FKQDatabase()
{
	BuildSkills();
	BuildClasses();
	BuildItems();
	BuildEnemies();
	BuildQuests();
	BuildMaps();
}

// ---------------------------------------------------------------------------
// Compétences
// ---------------------------------------------------------------------------
void FKQDatabase::BuildSkills()
{
	auto Add = [this](const TCHAR* Id, const TCHAR* Name, const TCHAR* Desc, EKQSkillEffect Effect, EKQElement Element,
		int32 Cost, float Power, EKQStatus Status, int32 Level)
	{
		FKQSkillDef S;
		S.Id = FName(Id);
		S.Name = Name;
		S.Desc = Desc;
		S.Effect = Effect;
		S.Element = Element;
		S.Cost = Cost;
		S.Power = Power;
		S.Status = Status;
		S.UnlockLevel = Level;
		Skills.Add(S.Id, S);
	};

	using E = EKQSkillEffect;
	using L = EKQElement;
	using St = EKQStatus;

	// Développeur Full-Stack
	Add(TEXT("SK_DEBUG"), TEXT("Débogage"), TEXT("Traque le défaut ligne par ligne. Gros dégâts Logiciel."), E::Damage, L::Logiciel, 5, 1.8f, St::None, 1);
	Add(TEXT("SK_REFACTOR"), TEXT("Refactoring"), TEXT("Nettoie son propre code. Restaure 35 % des PV."), E::Heal, L::None, 8, 0.35f, St::None, 2);
	Add(TEXT("SK_COMPILE"), TEXT("Compilation -O3"), TEXT("Optimise ses routines : Overclock pendant 3 tours."), E::BuffSelf, L::None, 10, 1.f, St::Overclock, 4);
	Add(TEXT("SK_BREAKPOINT"), TEXT("Point d'arrêt"), TEXT("Dégâts Logiciel et gèle la cible un tour."), E::Debuff, L::Logiciel, 9, 1.1f, St::Gele, 6);
	Add(TEXT("SK_CICD"), TEXT("Déploiement continu"), TEXT("Pipeline CI/CD : dégâts Réseau à toutes les menaces."), E::DamageAll, L::Reseau, 14, 1.3f, St::None, 8);
	Add(TEXT("SK_HOTFIX"), TEXT("Hotfix"), TEXT("Correctif d'urgence : soigne les altérations et 50 % des PV."), E::Cure, L::None, 16, 0.5f, St::None, 11);
	Add(TEXT("SK_REWRITE"), TEXT("Réécriture totale"), TEXT("Tout recommencer from scratch. Dégâts Logiciel dévastateurs."), E::Damage, L::Logiciel, 24, 3.2f, St::None, 14);

	// Administrateur Système
	Add(TEXT("SK_PING"), TEXT("Ping de la mort"), TEXT("Paquet ICMP surdimensionné. Gros dégâts Réseau."), E::Damage, L::Reseau, 5, 1.7f, St::None, 1);
	Add(TEXT("SK_FIREWALL"), TEXT("Pare-feu"), TEXT("Règles iptables strictes : Bouclier pendant 3 tours."), E::BuffSelf, L::None, 6, 1.f, St::Bouclier, 2);
	Add(TEXT("SK_REBOOT"), TEXT("Redémarrage"), TEXT("Ça règle 90 % des problèmes. Restaure 40 % des PV."), E::Heal, L::None, 9, 0.4f, St::None, 4);
	Add(TEXT("SK_QUARANTINE"), TEXT("Quarantaine"), TEXT("Isole la menace : dégâts Matériel et gel un tour."), E::Debuff, L::Materiel, 9, 1.1f, St::Gele, 6);
	Add(TEXT("SK_PATCHALL"), TEXT("Patch Tuesday"), TEXT("Mise à jour massive : dégâts Matériel à toutes les menaces."), E::DamageAll, L::Materiel, 14, 1.3f, St::None, 8);
	Add(TEXT("SK_RAID"), TEXT("Restauration RAID"), TEXT("Reconstruit les disques : soigne les altérations et 60 % des PV."), E::Cure, L::None, 16, 0.6f, St::None, 11);
	Add(TEXT("SK_KILL9"), TEXT("sudo kill -9"), TEXT("Termine le processus sans sommation. Dégâts Matériel dévastateurs."), E::Damage, L::Materiel, 24, 3.2f, St::None, 14);

	// Hacker Éthique
	Add(TEXT("SK_SQLI"), TEXT("Injection SQL"), TEXT("' OR 1=1 -- Gros dégâts Logiciel."), E::Damage, L::Logiciel, 5, 1.8f, St::None, 1);
	Add(TEXT("SK_PROXY"), TEXT("Proxy furtif"), TEXT("Masque son adresse : Bouclier pendant 3 tours."), E::BuffSelf, L::None, 6, 1.f, St::Bouclier, 2);
	Add(TEXT("SK_PHISH"), TEXT("Phishing inversé"), TEXT("Piège la menace : dégâts Réseau et Infection."), E::Debuff, L::Reseau, 7, 1.0f, St::Infecte, 4);
	Add(TEXT("SK_DDOS"), TEXT("DDoS"), TEXT("Submerge l'adversaire : dégâts Réseau à toutes les menaces."), E::DamageAll, L::Reseau, 12, 1.3f, St::None, 6);
	Add(TEXT("SK_OVERCLOCK"), TEXT("Overclocking"), TEXT("Pousse le processeur dans ses retranchements : Overclock 3 tours."), E::BuffSelf, L::None, 10, 1.f, St::Overclock, 8);
	Add(TEXT("SK_BACKUP"), TEXT("Sauvegarde incrémentale"), TEXT("Restaure un état antérieur : 45 % des PV."), E::Heal, L::None, 12, 0.45f, St::None, 10);
	Add(TEXT("SK_ZERODAY"), TEXT("Exploit inédit"), TEXT("Une faille que personne ne connaît. Dégâts Matériel dévastateurs."), E::Damage, L::Materiel, 24, 3.4f, St::None, 14);
}

// ---------------------------------------------------------------------------
// Classes jouables
// ---------------------------------------------------------------------------
void FKQDatabase::BuildClasses()
{
	auto Add = [this](const TCHAR* Id, const TCHAR* Name, const TCHAR* Desc, const FKQStats& Base, const FKQStats& Growth,
		const TArray<FName>& InSkills, const FLinearColor& Color)
	{
		FKQClassDef C;
		C.Id = FName(Id);
		C.Name = Name;
		C.Desc = Desc;
		C.Base = Base;
		C.Growth = Growth;
		C.Skills = InSkills;
		C.Color = Color;
		C.StartWeapon = FName(TEXT("W_MEMBRANE"));
		C.StartArmor = FName(TEXT("A_TSHIRT"));
		Classes.Add(C.Id, C);
		ClassOrder.Add(C.Id);
	};

	Add(TEXT("CLS_DEV"), TEXT("Développeur Full-Stack"),
		TEXT("Polyvalent et redoutable. Maîtrise le Logiciel et le Réseau, et sait réparer ses propres erreurs."),
		FKQStats(100, 40, 12, 8, 10, 6), FKQStats(12, 5, 3, 2, 1, 1),
		{ FName(TEXT("SK_DEBUG")), FName(TEXT("SK_REFACTOR")), FName(TEXT("SK_COMPILE")), FName(TEXT("SK_BREAKPOINT")),
		  FName(TEXT("SK_CICD")), FName(TEXT("SK_HOTFIX")), FName(TEXT("SK_REWRITE")) },
		FLinearColor(0.15f, 0.55f, 1.f));

	Add(TEXT("CLS_SYS"), TEXT("Administrateur Système"),
		TEXT("Un roc. Beaucoup de PV, une défense solide, et des commandes Réseau et Matériel imparables."),
		FKQStats(130, 32, 10, 12, 7, 4), FKQStats(16, 4, 2, 3, 1, 1),
		{ FName(TEXT("SK_PING")), FName(TEXT("SK_FIREWALL")), FName(TEXT("SK_REBOOT")), FName(TEXT("SK_QUARANTINE")),
		  FName(TEXT("SK_PATCHALL")), FName(TEXT("SK_RAID")), FName(TEXT("SK_KILL9")) },
		FLinearColor(0.2f, 0.85f, 0.4f));

	Add(TEXT("CLS_HACK"), TEXT("Hacker Éthique"),
		TEXT("Rapide et chanceux. Fragile, mais ses critiques et ses attaques de zone font des ravages."),
		FKQStats(85, 50, 13, 6, 14, 12), FKQStats(10, 6, 3, 2, 2, 1),
		{ FName(TEXT("SK_SQLI")), FName(TEXT("SK_PROXY")), FName(TEXT("SK_PHISH")), FName(TEXT("SK_DDOS")),
		  FName(TEXT("SK_OVERCLOCK")), FName(TEXT("SK_BACKUP")), FName(TEXT("SK_ZERODAY")) },
		FLinearColor(0.75f, 0.25f, 1.f));
}

// ---------------------------------------------------------------------------
// Objets
// ---------------------------------------------------------------------------
void FKQDatabase::BuildItems()
{
	auto Add = [this](const TCHAR* Id, const TCHAR* Name, const TCHAR* Desc, EKQItemType Type, EKQItemEffect Effect, int32 Value, int32 Price)
	{
		FKQItemDef I;
		I.Id = FName(Id);
		I.Name = Name;
		I.Desc = Desc;
		I.Type = Type;
		I.Effect = Effect;
		I.Value = Value;
		I.Price = Price;
		Items.Add(I.Id, I);
	};

	using T = EKQItemType;
	using X = EKQItemEffect;

	// Consommables
	Add(TEXT("I_CAFE"), TEXT("Café"), TEXT("Un café bien noir. Restaure 50 PV."), T::Consumable, X::HealHP, 50, 15);
	Add(TEXT("I_ESPRESSO"), TEXT("Double espresso"), TEXT("Le carburant des mises en production. Restaure 150 PV."), T::Consumable, X::HealHP, 150, 45);
	Add(TEXT("I_ENERGY"), TEXT("Boisson énergisante"), TEXT("Taurine et caféine. Restaure 30 RAM."), T::Consumable, X::HealRAM, 30, 25);
	Add(TEXT("I_PATCH"), TEXT("Patch de sécurité"), TEXT("Supprime les altérations d'état (Infecté, Gelé)."), T::Consumable, X::Cure, 0, 20);
	Add(TEXT("I_KIT"), TEXT("Kit de restauration"), TEXT("Image système complète. Restaure tous les PV et toute la RAM."), T::Consumable, X::FullRestore, 0, 150);
	Add(TEXT("I_LOGICBOMB"), TEXT("Bombe logique"), TEXT("Inflige 80 dégâts directs à toutes les menaces (combat uniquement)."), T::Consumable, X::DamageAll, 80, 80);

	// Armes (bonus de CPU)
	Add(TEXT("W_MEMBRANE"), TEXT("Clavier à membrane"), TEXT("Le clavier fourni avec le PC. CPU +2."), T::Weapon, X::None, 2, 10);
	Add(TEXT("W_MECA"), TEXT("Clavier mécanique"), TEXT("Switchs bleus, très bruyants. CPU +6."), T::Weapon, X::None, 6, 120);
	Add(TEXT("W_SOURIS"), TEXT("Souris gaming 16000 DPI"), TEXT("Précision chirurgicale. CPU +12."), T::Weapon, X::None, 12, 400);
	Add(TEXT("W_SOLDER"), TEXT("Fer à souder sacré"), TEXT("Relique des premiers électroniciens. CPU +16."), T::Weapon, X::None, 16, 600);
	Add(TEXT("W_RGB"), TEXT("Clavier RGB légendaire"), TEXT("Chaque touche brille d'une couleur différente. CPU +22."), T::Weapon, X::None, 22, 1200);

	// Armures (bonus de Pare-feu)
	Add(TEXT("A_TSHIRT"), TEXT("T-shirt geek"), TEXT("\"There's no place like 127.0.0.1\". Pare-feu +1."), T::Armor, X::None, 1, 5);
	Add(TEXT("A_HOODIE"), TEXT("Hoodie à capuche"), TEXT("L'uniforme officiel du hacker. Pare-feu +4."), T::Armor, X::None, 4, 90);
	Add(TEXT("A_CASQUE"), TEXT("Casque anti-bruit"), TEXT("Isole de toutes les distractions. Pare-feu +9."), T::Armor, X::None, 9, 350);
	Add(TEXT("A_FARADAY"), TEXT("Cage de Faraday portative"), TEXT("Aucune onde ne passe. Pare-feu +13."), T::Armor, X::None, 13, 700);
	Add(TEXT("A_FIBRE"), TEXT("Armure en fibre optique"), TEXT("Tissée de lumière. Pare-feu +18."), T::Armor, X::None, 18, 1100);

	// Objets clés
	Add(TEXT("K_SSH"), TEXT("Clé SSH"), TEXT("Une clé privée RSA 4096 bits. Ouvre l'accès au Datacenter."), T::Key, X::None, 0, 0);
	Add(TEXT("K_ROOT"), TEXT("Certificat Root"), TEXT("Le certificat racine de l'entreprise. Ouvre l'accès au Noyau."), T::Key, X::None, 0, 0);
}

// ---------------------------------------------------------------------------
// Menaces
// ---------------------------------------------------------------------------
void FKQDatabase::BuildEnemies()
{
	auto Add = [this](const TCHAR* Id, const TCHAR* Name, const TCHAR* Face, const FKQStats& Stats, EKQElement Weakness,
		const TArray<FKQEnemyAbilityDef>& Abilities, int32 XP, int32 Gold, const TCHAR* Drop, int32 DropChance,
		const FLinearColor& Color, bool bBoss)
	{
		FKQEnemyDef D;
		D.Id = FName(Id);
		D.Name = Name;
		D.Face = Face;
		D.Stats = Stats;
		D.Weakness = Weakness;
		D.Abilities = Abilities;
		D.XP = XP;
		D.Gold = Gold;
		D.Drop = Drop ? FName(Drop) : NAME_None;
		D.DropChance = DropChance;
		D.Color = Color;
		D.bBoss = bBoss;
		Enemies.Add(D.Id, D);
	};

	using A = EKQEnemyAbility;
	using L = EKQElement;
	using AB = FKQEnemyAbilityDef;

	// --- Zone 1 : Réseau Local
	Add(TEXT("E_BUG"), TEXT("Bug mineur"), TEXT("}(o_o){"), FKQStats(28, 0, 9, 3, 6, 3), L::Logiciel,
		{}, 10, 6, TEXT("I_CAFE"), 25, FLinearColor(0.55f, 0.8f, 0.2f), false);
	Add(TEXT("E_SPAM"), TEXT("Spam"), TEXT("[$_$]"), FKQStats(22, 0, 8, 2, 12, 5), L::Reseau,
		{ AB(A::HeavyHit, 15, TEXT("Pièce jointe piégée")) }, 9, 8, TEXT("I_ENERGY"), 15, FLinearColor(0.95f, 0.85f, 0.2f), false);
	Add(TEXT("E_COOKIE"), TEXT("Cookie traqueur"), TEXT("(@_@)"), FKQStats(35, 0, 10, 5, 8, 4), L::Logiciel,
		{ AB(A::Infect, 25, TEXT("Pistage publicitaire")) }, 14, 10, TEXT("I_PATCH"), 20, FLinearColor(0.75f, 0.5f, 0.25f), false);
	Add(TEXT("E_POPUP"), TEXT("Pop-up publicitaire"), TEXT("[!][X]"), FKQStats(30, 0, 11, 4, 10, 4), L::Reseau,
		{ AB(A::Freeze, 15, TEXT("Fenêtre modale")) }, 12, 9, TEXT("I_CAFE"), 20, FLinearColor(1.f, 0.4f, 0.7f), false);
	Add(TEXT("E_BUG_ORIGINEL"), TEXT("Le Bug Originel"), TEXT(">:{ 0xDEAD }"), FKQStats(340, 0, 24, 9, 8, 5), L::Logiciel,
		{ AB(A::HeavyHit, 25, TEXT("Segfault")), AB(A::Infect, 20, TEXT("Corruption mémoire")) },
		150, 120, TEXT("I_ESPRESSO"), 100, FLinearColor(0.4f, 0.9f, 0.1f), true);

	// --- Zone 2 : Datacenter
	Add(TEXT("E_WORM"), TEXT("Ver réseau"), TEXT("~~(o-o)~~"), FKQStats(60, 0, 26, 14, 11, 4), L::Reseau,
		{ AB(A::Infect, 30, TEXT("Réplication")) }, 50, 25, TEXT("I_ESPRESSO"), 15, FLinearColor(0.85f, 0.45f, 0.55f), false);
	Add(TEXT("E_TROJAN"), TEXT("Cheval de Troie"), TEXT("|=(ò_ó)=|"), FKQStats(85, 0, 30, 18, 7, 4), L::Materiel,
		{ AB(A::HeavyHit, 25, TEXT("Charge utile")) }, 62, 35, TEXT("I_PATCH"), 25, FLinearColor(0.6f, 0.4f, 0.2f), false);
	Add(TEXT("E_ADWARE"), TEXT("Adware"), TEXT("<$ ¤ $>"), FKQStats(55, 0, 24, 10, 16, 6), L::Logiciel,
		{ AB(A::DrainRAM, 30, TEXT("Bannière vampire")) }, 45, 30, TEXT("I_ENERGY"), 30, FLinearColor(1.f, 0.7f, 0.1f), false);
	Add(TEXT("E_KEYLOG"), TEXT("Keylogger"), TEXT("[#_#]"), FKQStats(65, 0, 27, 12, 13, 5), L::Logiciel,
		{ AB(A::Freeze, 20, TEXT("Capture de frappe")) }, 55, 28, TEXT("I_CAFE"), 30, FLinearColor(0.5f, 0.5f, 0.6f), false);
	Add(TEXT("E_RANSOM"), TEXT("Rançongiciel Cryptor"), TEXT("[ $ ò_ó $ ]"), FKQStats(780, 0, 46, 22, 10, 6), L::Materiel,
		{ AB(A::Freeze, 20, TEXT("Chiffrement AES-256")), AB(A::HeavyHit, 25, TEXT("Demande de rançon")), AB(A::HealSelf, 15, TEXT("Décryptage partiel")) },
		500, 400, TEXT("I_KIT"), 100, FLinearColor(0.9f, 0.15f, 0.15f), true);

	// --- Zone 3 : Le Noyau
	Add(TEXT("E_ROOTKIT"), TEXT("Rootkit"), TEXT("<(¬_¬)>"), FKQStats(140, 0, 46, 26, 10, 6), L::Materiel,
		{ AB(A::HeavyHit, 25, TEXT("Escalade de privilèges")) }, 140, 60, TEXT("I_KIT"), 8, FLinearColor(0.3f, 0.3f, 0.35f), false);
	Add(TEXT("E_BOTNET"), TEXT("Botnet zombie"), TEXT("(x_x)(x_x)"), FKQStats(110, 0, 42, 20, 12, 5), L::Reseau,
		{ AB(A::Infect, 30, TEXT("Infection en essaim")) }, 125, 55, TEXT("I_ESPRESSO"), 25, FLinearColor(0.4f, 0.7f, 0.4f), false);
	Add(TEXT("E_LEAK"), TEXT("Fuite mémoire"), TEXT("{0_0}..."), FKQStats(120, 0, 40, 22, 9, 5), L::Logiciel,
		{ AB(A::DrainRAM, 35, TEXT("malloc() sans free()")) }, 130, 50, TEXT("I_ENERGY"), 35, FLinearColor(0.3f, 0.5f, 0.9f), false);
	Add(TEXT("E_GLITCH"), TEXT("Glitch quantique"), TEXT("?(%_#)?"), FKQStats(90, 0, 48, 18, 18, 8), L::Materiel,
		{ AB(A::Freeze, 25, TEXT("Superposition d'états")) }, 150, 70, TEXT("I_LOGICBOMB"), 15, FLinearColor(0.9f, 0.3f, 1.f), false);
	Add(TEXT("E_ZERODAY"), TEXT("Le Zéro-Day"), TEXT("<<[ 0 ¬ 0 ]>>"), FKQStats(1100, 0, 62, 32, 14, 10), L::None,
		{ AB(A::HeavyHit, 25, TEXT("Exploit inconnu")), AB(A::Infect, 20, TEXT("Charge virale")),
		  AB(A::Freeze, 15, TEXT("Kernel Panic")), AB(A::HealSelf, 10, TEXT("Auto-mutation")) },
		0, 0, nullptr, 0, FLinearColor(1.f, 0.05f, 0.25f), true);
}

// ---------------------------------------------------------------------------
// Quêtes
// ---------------------------------------------------------------------------
void FKQDatabase::BuildQuests()
{
	auto Add = [this](const FKQQuestDef& Q)
	{
		Quests.Add(Q.Id, Q);
		QuestOrder.Add(Q.Id);
	};

	{
		FKQQuestDef Q;
		Q.Id = FName(TEXT("Q_MAIN1"));
		Q.Title = TEXT("Le Bug Originel");
		Q.Desc = TEXT("Vaincre le Bug Originel, tapi dans la salle serveur au centre du Réseau Local (à l'est du Bureau).");
		Q.TargetFlag = FName(TEXT("BOSS_LAN"));
		Q.IntroLines = {
			TEXT("Ada : Ah, te voilà enfin, Root ! Le réseau de NeoCorp est en train de s'effondrer."),
			TEXT("Ada : Des bugs, des spams, des cookies traqueurs... tout a commencé avec l'apparition du Bug Originel."),
			TEXT("Ada : Il s'est retranché dans la salle serveur du Réseau Local, à l'est d'ici. Élimine-le !"),
			TEXT("Ada : Passe voir le marchand et l'Antivirus avant de partir. Et sauvegarde souvent au terminal !") };
		Q.ProgressLine = TEXT("Ada : Le Bug Originel est toujours actif. Sa salle serveur est au centre du Réseau Local.");
		Q.CompleteLines = {
			TEXT("Ada : Incroyable ! Le Réseau Local respire à nouveau."),
			TEXT("Ada : Prends cette Clé SSH. Elle t'ouvrira l'accès au Datacenter, à l'extrémité est du réseau.") };
		Q.RewardXP = 100;
		Q.RewardGold = 100;
		Q.RewardItem = FName(TEXT("K_SSH"));
		Q.RewardItemCount = 1;
		Q.bMain = true;
		Add(Q);
	}
	{
		FKQQuestDef Q;
		Q.Id = FName(TEXT("Q_MAIN2"));
		Q.Title = TEXT("Rançon numérique");
		Q.Desc = TEXT("Neutraliser le Rançongiciel Cryptor, retranché au fond du Datacenter.");
		Q.Prereq = FName(TEXT("Q_MAIN1"));
		Q.TargetFlag = FName(TEXT("BOSS_DC"));
		Q.IntroLines = {
			TEXT("Ada : Mauvaise nouvelle. Un rançongiciel vient de chiffrer tous les serveurs du Datacenter."),
			TEXT("Ada : Il exige 1000 bitcoins... Hors de question de payer ! Va le neutraliser."),
			TEXT("Ada : La Technicienne Grace est sur place. Elle pourra t'aider.") };
		Q.ProgressLine = TEXT("Ada : Le Cryptor tient toujours le Datacenter en otage. Courage !");
		Q.CompleteLines = {
			TEXT("Ada : Les serveurs sont déchiffrés ! Tu es une légende, Root."),
			TEXT("Ada : Voici le Certificat Root. Avec lui, tu pourras descendre jusqu'au Noyau.") };
		Q.RewardXP = 300;
		Q.RewardGold = 300;
		Q.RewardItem = FName(TEXT("K_ROOT"));
		Q.RewardItemCount = 1;
		Q.bMain = true;
		Add(Q);
	}
	{
		FKQQuestDef Q;
		Q.Id = FName(TEXT("Q_MAIN3"));
		Q.Title = TEXT("Kernel Panic");
		Q.Desc = TEXT("Descendre au Noyau par le Datacenter et éliminer la faille Zéro-Day.");
		Q.Prereq = FName(TEXT("Q_MAIN2"));
		Q.TargetFlag = FKQDatabase::FlagBossFinal();
		Q.IntroLines = {
			TEXT("Ada : Tout remonte au Noyau. Quelque chose d'inconnu s'y est logé : une faille Zéro-Day."),
			TEXT("Ada : Personne ne l'a jamais vue. Personne n'a de correctif. Sauf toi, peut-être."),
			TEXT("Ada : Le passage vers le Noyau se trouve derrière la salle du Cryptor. Bonne chance, Root.") };
		Q.ProgressLine = TEXT("Ada : Le système entier compte sur toi. Le Noyau t'attend.");
		Q.CompleteLines = { TEXT("Ada : Tu as sauvé NeoCorp. Merci, Root.") };
		Q.RewardXP = 0;
		Q.bMain = true;
		Add(Q);
	}
	{
		FKQQuestDef Q;
		Q.Id = FName(TEXT("Q_SPAM"));
		Q.Title = TEXT("Boîte de réception saturée");
		Q.Desc = TEXT("Supprimer 5 Spams dans le Réseau Local pour Kévin le stagiaire.");
		Q.TargetEnemy = FName(TEXT("E_SPAM"));
		Q.Count = 5;
		Q.IntroLines = {
			TEXT("Kévin : Euh... salut. J'ai cliqué sur un lien \"Vous avez gagné un iPhone\"..."),
			TEXT("Kévin : Depuis, ma boîte mail déborde de spams. Ils se baladent dans le Réseau Local !"),
			TEXT("Kévin : Tu pourrais en supprimer 5 ? Je te revaudrai ça, promis.") };
		Q.ProgressLine = TEXT("Kévin : Il en reste encore... Je ne cliquerai plus jamais sur rien, juré.");
		Q.CompleteLines = {
			TEXT("Kévin : Ma boîte de réception est vide ! Inbox zéro, enfin !"),
			TEXT("Kévin : Tiens, prends mes réserves de café. J'en aurai plus besoin que toi... non, en fait, prends-les.") };
		Q.RewardXP = 60;
		Q.RewardGold = 50;
		Q.RewardItem = FName(TEXT("I_ESPRESSO"));
		Q.RewardItemCount = 2;
		Add(Q);
	}
	{
		FKQQuestDef Q;
		Q.Id = FName(TEXT("Q_COOKIES"));
		Q.Title = TEXT("Consentement non recueilli");
		Q.Desc = TEXT("Éliminer 4 Cookies traqueurs pour Inès, la juriste RGPD.");
		Q.TargetEnemy = FName(TEXT("E_COOKIE"));
		Q.Count = 4;
		Q.IntroLines = {
			TEXT("Inès : Des cookies traqueurs collectent des données sans consentement. C'est illégal !"),
			TEXT("Inès : Article 7 du RGPD. Supprime-en 4, et je fermerai les yeux sur ton historique de navigation.") };
		Q.ProgressLine = TEXT("Inès : Ces cookies pistent encore les utilisateurs. Continue !");
		Q.CompleteLines = {
			TEXT("Inès : Parfait. La conformité est rétablie."),
			TEXT("Inès : Voici une compensation, et un kit de restauration. Tout est documenté, bien sûr.") };
		Q.RewardXP = 80;
		Q.RewardGold = 80;
		Q.RewardItem = FName(TEXT("I_KIT"));
		Q.RewardItemCount = 1;
		Add(Q);
	}
	{
		FKQQuestDef Q;
		Q.Id = FName(TEXT("Q_WORMS"));
		Q.Title = TEXT("Contamination");
		Q.Desc = TEXT("Éliminer 6 Vers réseau dans le Datacenter pour Grace.");
		Q.TargetEnemy = FName(TEXT("E_WORM"));
		Q.Count = 6;
		Q.IntroLines = {
			TEXT("Grace : Les vers réseau se répliquent de baie en baie. À ce rythme, plus un seul serveur ne sera sain."),
			TEXT("Grace : Élimine-en 6. Je t'offrirai mon équipement de protection personnel.") };
		Q.ProgressLine = TEXT("Grace : Ils se répliquent encore. Vise leur faiblesse : le Réseau.");
		Q.CompleteLines = {
			TEXT("Grace : La contamination est contenue. Beau travail."),
			TEXT("Grace : Voici ma Cage de Faraday portative. Aucune onde ne te traversera.") };
		Q.RewardXP = 250;
		Q.RewardGold = 200;
		Q.RewardItem = FName(TEXT("A_FARADAY"));
		Q.RewardItemCount = 1;
		Add(Q);
	}
	{
		FKQQuestDef Q;
		Q.Id = FName(TEXT("Q_LEAK"));
		Q.Title = TEXT("Ramasse-miettes");
		Q.Desc = TEXT("Libérer 5 Fuites mémoire dans le Noyau pour le Processus orphelin.");
		Q.TargetEnemy = FName(TEXT("E_LEAK"));
		Q.Count = 5;
		Q.IntroLines = {
			TEXT("Processus orphelin : Mon parent a été tué... Personne ne viendra récupérer mon code de sortie."),
			TEXT("Processus orphelin : Mais les fuites mémoire, elles, dévorent le Noyau. Libère-en 5, s'il te plaît.") };
		Q.ProgressLine = TEXT("Processus orphelin : La mémoire fuit toujours...");
		Q.CompleteLines = {
			TEXT("Processus orphelin : La mémoire est libérée. init va enfin pouvoir m'adopter."),
			TEXT("Processus orphelin : Prends ceci. Je n'en aurai plus besoin.") };
		Q.RewardXP = 600;
		Q.RewardGold = 300;
		Q.RewardItem = FName(TEXT("I_KIT"));
		Q.RewardItemCount = 2;
		Add(Q);
	}
}

// ---------------------------------------------------------------------------
// Cartes
// ---------------------------------------------------------------------------
namespace
{
	FKQNpcDef MakeNpc(const TCHAR* Name, EKQNpcRole Role, const TArray<FString>& Lines, const FLinearColor& Color,
		const TArray<FName>& Quests = TArray<FName>(), const TArray<FName>& Shop = TArray<FName>())
	{
		FKQNpcDef N;
		N.Name = Name;
		N.Role = Role;
		N.Lines = Lines;
		N.Color = Color;
		N.Quests = Quests;
		N.ShopItems = Shop;
		return N;
	}

	FKQWarpDef MakeWarp(TCHAR Symbol, int32 TargetMap, FIntPoint TargetPos, const TCHAR* RequiredItem = nullptr, const TCHAR* Locked = nullptr)
	{
		FKQWarpDef W;
		W.Symbol = Symbol;
		W.TargetMap = TargetMap;
		W.TargetPos = TargetPos;
		W.RequiredItem = RequiredItem ? FName(RequiredItem) : NAME_None;
		W.LockedMessage = Locked ? Locked : TEXT("");
		return W;
	}

	FKQChestDef MakeChest(const TCHAR* Item, int32 Count, int32 Gold = 0)
	{
		FKQChestDef C;
		C.ItemId = Item ? FName(Item) : NAME_None;
		C.Count = Count;
		C.Gold = Gold;
		return C;
	}
}

void FKQDatabase::BuildMaps()
{
	// ===================== 0 : Le Bureau (village) =====================
	{
		FKQMapDef M;
		M.Name = TEXT("Le Bureau - Open Space NeoCorp");
		M.Rows = {
			TEXT("######################"),
			TEXT("#....................#"),
			TEXT("#..1.....####....2...#"),
			TEXT("#........#S.#........#"),
			TEXT("#..TT....#..#....TT..#"),
			TEXT("#........##.#........#"),
			TEXT("#....................a"),
			TEXT("#..3..............4..a"),
			TEXT("#....................#"),
			TEXT("#..TT....~~~~....TT..#"),
			TEXT("#........~~~~........#"),
			TEXT("#..5.................#"),
			TEXT("#....................#"),
			TEXT("######################"),
		};
		M.Npcs.Add(MakeNpc(TEXT("Ada, admin sys"), EKQNpcRole::QuestGiver,
			{ TEXT("Ada : Tout est calme... pour l'instant. Garde un oeil sur les journaux système.") },
			FLinearColor(0.9f, 0.3f, 0.3f),
			{ FName(TEXT("Q_MAIN1")), FName(TEXT("Q_MAIN2")), FName(TEXT("Q_MAIN3")) }));
		M.Npcs.Add(MakeNpc(TEXT("Marchand Cache"), EKQNpcRole::Shop,
			{ TEXT("Cache : Bienvenue ! Tout est en stock, je garde toujours une copie de tout.") },
			FLinearColor(1.f, 0.8f, 0.2f), {},
			{ FName(TEXT("I_CAFE")), FName(TEXT("I_ENERGY")), FName(TEXT("I_PATCH")), FName(TEXT("W_MECA")), FName(TEXT("A_HOODIE")) }));
		M.Npcs.Add(MakeNpc(TEXT("Antivirus"), EKQNpcRole::Healer,
			{ TEXT("Antivirus : Analyse complète en cours... 0 menace détectée. Tu es comme neuf !") },
			FLinearColor(0.3f, 1.f, 0.5f)));
		M.Npcs.Add(MakeNpc(TEXT("Kévin, stagiaire"), EKQNpcRole::QuestGiver,
			{ TEXT("Kévin : Merci encore pour les spams. Maintenant je lis les URL avant de cliquer !") },
			FLinearColor(0.6f, 0.6f, 1.f), { FName(TEXT("Q_SPAM")) }));
		M.Npcs.Add(MakeNpc(TEXT("Vieux Mainframe"), EKQNpcRole::Lore,
			{ TEXT("Mainframe : Biiip... Je tourne sans interruption depuis 1974. J'en ai vu passer, des menaces."),
			  TEXT("Mainframe : Un conseil, jeune processus : chaque menace a une faiblesse. Logiciel, Réseau ou Matériel."),
			  TEXT("Mainframe : Frapper une faiblesse inflige 50 % de dégâts en plus. Elle est indiquée sous chaque menace."),
			  TEXT("Mainframe : Et n'oublie pas : un bon Bouclier ou un Overclock bien placé valent mieux qu'un café.") },
			FLinearColor(0.6f, 0.6f, 0.6f)));
		M.Warps.Add(MakeWarp('a', 1, FIntPoint(1, 1)));
		M.StartPos = FIntPoint(10, 6);
		M.EncounterRate = 0;
		M.FloorColor = FLinearColor(0.55f, 0.56f, 0.62f);
		M.AltFloorColor = FLinearColor(0.48f, 0.5f, 0.56f);
		M.EncounterColor = M.FloorColor;
		M.WallColor = FLinearColor(0.12f, 0.17f, 0.32f);
		M.ObstacleColor = FLinearColor(0.15f, 0.6f, 0.2f);
		M.WallHeight = 1.4f;
		Maps.Add(M);
	}

	// ===================== 1 : Le Réseau Local =====================
	{
		FKQMapDef M;
		M.Name = TEXT("Le Réseau Local (LAN)");
		M.Rows = {
			TEXT("##############################"),
			TEXT("b,,,,,,,,,,TT,,,,,,,,,,,,,,,,#"),
			TEXT("b,,,,,,,,,,TT,,,,,,,,,C,,,,,,#"),
			TEXT("#,,,,,..........,,,,,,,,,,,,,#"),
			TEXT("#,,,,,.~~~~~~~~.,,,,,TTTT,,,,#"),
			TEXT("#,C,,,.~~~~~~~~.,,,,,,,,,,,,,#"),
			TEXT("#,,,,,..........,,,,,,,1,,,,,#"),
			TEXT("#,,TT,,,,,,,,,,,,,,,,,,,,,,,,#"),
			TEXT("#,,TT,,,,,,,,,######,,,,,,,,,#"),
			TEXT("#,,,,,,,,,,,,,#....#,,,,,,,,,#"),
			TEXT("#,,,,,,,,,,,,,#..B.#,,,,,,,,,#"),
			TEXT("#,,,,,,,,TT,,,#....#,,,,,,C,,#"),
			TEXT("#,,,,,,,,TT,,,##..##,,,,,,,,,c"),
			TEXT("#,,,,,,,,,,,,,,,,,,,,,,,,,,,,c"),
			TEXT("#,,,,,,,,,,,,,,,,,,,,,,,,,,,,#"),
			TEXT("##############################"),
		};
		M.Npcs.Add(MakeNpc(TEXT("Inès, juriste RGPD"), EKQNpcRole::QuestGiver,
			{ TEXT("Inès : Grâce à toi, nos bannières de consentement sont enfin conformes.") },
			FLinearColor(0.9f, 0.5f, 0.9f), { FName(TEXT("Q_COOKIES")) }));
		M.Warps.Add(MakeWarp('b', 0, FIntPoint(20, 6)));
		M.Warps.Add(MakeWarp('c', 2, FIntPoint(1, 1), TEXT("K_SSH"),
			TEXT("Système : Accès refusé (publickey). Il faut une Clé SSH pour entrer dans le Datacenter.")));
		M.Chests.Add(MakeChest(TEXT("I_ENERGY"), 2));
		M.Chests.Add(MakeChest(nullptr, 0, 60));
		M.Chests.Add(MakeChest(TEXT("A_HOODIE"), 1));
		M.EnemyPool = { FName(TEXT("E_BUG")), FName(TEXT("E_SPAM")), FName(TEXT("E_COOKIE")), FName(TEXT("E_POPUP")) };
		M.MaxGroup = 3;
		M.EncounterRate = 9;
		M.BossId = FName(TEXT("E_BUG_ORIGINEL"));
		M.BossFlag = FName(TEXT("BOSS_LAN"));
		M.BossIntro = {
			TEXT("??? : 0xDEADBEEF... Qui ose pénétrer dans ma salle serveur ?"),
			TEXT("Le Bug Originel : J'étais là avant tous les autres. Je suis la première erreur, l'origine de toutes !"),
			TEXT("Le Bug Originel : Personne ne m'a jamais corrigé. Ce n'est pas toi qui vas commencer !") };
		M.FloorColor = FLinearColor(0.1f, 0.28f, 0.16f);
		M.AltFloorColor = FLinearColor(0.12f, 0.32f, 0.18f);
		M.EncounterColor = FLinearColor(0.08f, 0.4f, 0.2f);
		M.WallColor = FLinearColor(0.06f, 0.09f, 0.07f);
		M.ObstacleColor = FLinearColor(0.9f, 0.45f, 0.1f);
		M.WallHeight = 1.2f;
		Maps.Add(M);
	}

	// ===================== 2 : Le Datacenter =====================
	{
		FKQMapDef M;
		M.Name = TEXT("Le Datacenter");
		M.Rows = {
			TEXT("############################"),
			TEXT("d..........#,,,,,,,,,,,,,,,#"),
			TEXT("d..1.......#,,,#,,,#,,,#,,,#"),
			TEXT("#.......2..#,,,#,,,#,,,#,,,#"),
			TEXT("#....S.....#,,,#,C,#,,,#,,,#"),
			TEXT("#..........#,,,#,,,#,,,#,,,#"),
			TEXT("#####..#####,,,,,,,,,,,,,,,#"),
			TEXT("#,,,,,,,,,,,,,,,#,,,#,,,#,,#"),
			TEXT("#,,,#,,,#,,,#,,,#,,,#,,,#,,#"),
			TEXT("#,C,#,,,#,,,#,,,#,,,#,,,#,,#"),
			TEXT("#,,,#,,,#,,,#,,,,,,,,,,,,,,#"),
			TEXT("#,,,,,,,,,,,#######..#######"),
			TEXT("#,,,,,,,,,,,#.............e#"),
			TEXT("#,,,,,,,,,,,#......B......e#"),
			TEXT("#,,,,,,,,,,,#.............C#"),
			TEXT("############################"),
		};
		M.Npcs.Add(MakeNpc(TEXT("Grace, technicienne"), EKQNpcRole::QuestGiver,
			{ TEXT("Grace : Les baies tiennent le coup. On a encore de la marge sur le refroidissement.") },
			FLinearColor(0.3f, 0.8f, 1.f), { FName(TEXT("Q_WORMS")) }));
		M.Npcs.Add(MakeNpc(TEXT("Revendeur Swap"), EKQNpcRole::Shop,
			{ TEXT("Swap : Matériel reconditionné, garanti trois jours. Ou deux.") },
			FLinearColor(1.f, 0.8f, 0.2f), {},
			{ FName(TEXT("I_ESPRESSO")), FName(TEXT("I_ENERGY")), FName(TEXT("I_PATCH")), FName(TEXT("I_KIT")),
			  FName(TEXT("I_LOGICBOMB")), FName(TEXT("W_SOURIS")), FName(TEXT("A_CASQUE")) }));
		M.Warps.Add(MakeWarp('d', 1, FIntPoint(28, 12)));
		M.Warps.Add(MakeWarp('e', 3, FIntPoint(1, 1), TEXT("K_ROOT"),
			TEXT("Système : Certificat invalide. Seul un Certificat Root permet de descendre jusqu'au Noyau.")));
		M.Chests.Add(MakeChest(TEXT("W_SOLDER"), 1));
		M.Chests.Add(MakeChest(TEXT("I_KIT"), 1));
		M.Chests.Add(MakeChest(nullptr, 0, 300));
		M.EnemyPool = { FName(TEXT("E_WORM")), FName(TEXT("E_TROJAN")), FName(TEXT("E_ADWARE")), FName(TEXT("E_KEYLOG")) };
		M.MaxGroup = 3;
		M.EncounterRate = 9;
		M.BossId = FName(TEXT("E_RANSOM"));
		M.BossFlag = FName(TEXT("BOSS_DC"));
		M.BossIntro = {
			TEXT("Cryptor : Tous vos fichiers ont été chiffrés. Payez 1000 bitcoins ou disparaissez !"),
			TEXT("Cryptor : ... Pas de bitcoins ? Alors je vais chiffrer ton code source aussi !") };
		M.FloorColor = FLinearColor(0.24f, 0.27f, 0.34f);
		M.AltFloorColor = FLinearColor(0.21f, 0.24f, 0.3f);
		M.EncounterColor = FLinearColor(0.16f, 0.19f, 0.3f);
		M.WallColor = FLinearColor(0.03f, 0.03f, 0.05f);
		M.ObstacleColor = FLinearColor(0.2f, 0.9f, 1.f);
		M.WallHeight = 2.2f;
		Maps.Add(M);
	}

	// ===================== 3 : Le Noyau =====================
	{
		FKQMapDef M;
		M.Name = TEXT("Le Noyau (Kernel Space)");
		M.Rows = {
			TEXT("########################"),
			TEXT("f,,,,,,,,,,,,,,,,,,,,,,#"),
			TEXT("f,,,,,,,,,,,,,,,,,,,,,,#"),
			TEXT("#,,~~~~,,,,,,,,,,~~~~,,#"),
			TEXT("#,,~~~~,,,S,,,,,,~~~~,,#"),
			TEXT("#,,,,,,,,,,,,,,,,,,,,,,#"),
			TEXT("#,,,,2,,,,,,,,,,,,1,,,,#"),
			TEXT("########,,,,,,,,########"),
			TEXT("#,,,,,,,,,,,,,,,,,,,,,,#"),
			TEXT("#,C,,,,,,,,3,,,,,,,,,C,#"),
			TEXT("#,,,,,,,,,,,,,,,,,,,,,,#"),
			TEXT("#########,,,,,,#########"),
			TEXT("#......................#"),
			TEXT("#..........B...........#"),
			TEXT("#......................#"),
			TEXT("########################"),
		};
		M.Npcs.Add(MakeNpc(TEXT("Daemon fidèle"), EKQNpcRole::Healer,
			{ TEXT("Daemon : Je tourne en arrière-plan depuis le démarrage. Laisse-moi restaurer tes ressources.") },
			FLinearColor(0.3f, 1.f, 0.5f)));
		M.Npcs.Add(MakeNpc(TEXT("Marché noir /dev/null"), EKQNpcRole::Shop,
			{ TEXT("/dev/null : Ce que tu achètes ici n'existe pas officiellement. Ni moi, d'ailleurs.") },
			FLinearColor(0.5f, 0.2f, 0.6f), {},
			{ FName(TEXT("I_ESPRESSO")), FName(TEXT("I_ENERGY")), FName(TEXT("I_KIT")), FName(TEXT("I_LOGICBOMB")),
			  FName(TEXT("W_RGB")), FName(TEXT("A_FIBRE")) }));
		M.Npcs.Add(MakeNpc(TEXT("Processus orphelin"), EKQNpcRole::QuestGiver,
			{ TEXT("Processus orphelin : init m'a adopté. Je me sens enfin chez moi.") },
			FLinearColor(0.8f, 0.8f, 0.5f), { FName(TEXT("Q_LEAK")) }));
		M.Warps.Add(MakeWarp('f', 2, FIntPoint(25, 13)));
		M.Chests.Add(MakeChest(TEXT("I_KIT"), 2));
		M.Chests.Add(MakeChest(TEXT("I_LOGICBOMB"), 3));
		M.EnemyPool = { FName(TEXT("E_ROOTKIT")), FName(TEXT("E_BOTNET")), FName(TEXT("E_LEAK")), FName(TEXT("E_GLITCH")) };
		M.MaxGroup = 2;
		M.EncounterRate = 10;
		M.BossId = FName(TEXT("E_ZERODAY"));
		M.BossFlag = FKQDatabase::FlagBossFinal();
		M.BossIntro = {
			TEXT("Le Zéro-Day : Tu ne me connais pas. Personne ne me connaît."),
			TEXT("Le Zéro-Day : Je suis la faille qu'aucun patch n'a prévue. La vulnérabilité ultime."),
			TEXT("Le Zéro-Day : Ton système... m'appartient déjà.") };
		M.FloorColor = FLinearColor(0.2f, 0.05f, 0.25f);
		M.AltFloorColor = FLinearColor(0.17f, 0.04f, 0.22f);
		M.EncounterColor = FLinearColor(0.28f, 0.07f, 0.32f);
		M.WallColor = FLinearColor(0.35f, 0.02f, 0.06f);
		M.ObstacleColor = FLinearColor(1.f, 0.2f, 0.3f);
		M.WallHeight = 1.8f;
		Maps.Add(M);
	}
}
