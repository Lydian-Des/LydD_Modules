#pragma once
#include <string>
//individual panel menu
struct Int_Switch_Item : MenuItem {
	MODULE_NAME* module;
	//each panel type sets this on creation, may as well default to 0
	int value = 0;
	int* send;
	void onAction(const event::Action& e) override {
		*send = value;
	}
};


struct Int_Switch_Menu : MenuItem {
	MODULE_NAME* module;
	int N = 1; //number of list items
	int* send; // int in module to send to
	std::string* labels; //array of labels for menu options
	Menu* createChildMenu() override {
		Menu* menu = new Menu;
		for (int m = 0; m < N; ++m) {
			Int_Switch_Item* itm = createMenuItem<Int_Switch_Item>(labels[m], CHECKMARK(*send == m));
			itm->module = module;
			itm->send = this->send;
			itm->value = m;
			menu->addChild(itm);
		}


		return menu;
	}
};
