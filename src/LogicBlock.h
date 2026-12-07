#pragma once
#include "rack.hpp"
#include <math.h>


namespace LydD {

    struct logicBlock {
        bool And;
        bool Xor;
        bool Nand;
        bool Nor;
        bool Not1;
        bool Not2;
        bool Flip1;
        bool Flop1;
        bool Flip2;
        bool Flop2;
        bool Ay;
        bool Bee;
        logicBlock() {
            this->And = false;
            this->Xor = false;
            this->Nand = false;
            this->Nor = false;
            this->Not1 = false;
            this->Not2 = false;
            this->Flip1 = false;
            this->Flop1 = false;
            this->Flip2 = false;
            this->Flop2 = false;
            this->Ay = false;
            this->Bee = false;
        }

        void AnB(float A, float B) {
            this->Ay = (A >= 1);
            this->Bee = (B >= 1);
        }

        void FLIPFLOP1(float A) {
            if ((A >= 1) && this->Flip1) {
                this->Flop1 = !this->Flop1;
                this->Flip1 = false;
            }
            this->Flip1 = (A < 1);
        }
        void FLIPFLOP2(float B) {
            if ((B >= 1) && this->Flip2) {
                this->Flop2 = !this->Flop2;
                this->Flip2 = false;
            }
            this->Flip2 = (B < 1);
        }

        void process() {
            this->And = (this->Ay) && (this->Bee);
            this->Xor = (this->Ay || this->Bee) && !this->And;
            this->Nand = !this->And;
            this->Nor = !(this->Ay || this->Bee);
            this->Not1 = !(this->Ay);
            this->Not2 = !(this->Bee);
            FLIPFLOP1(this->Ay);
            FLIPFLOP2(this->Bee);
        }
        //if paired, results for this block will cascade with results from the previous block
        void processPair(logicBlock* pair) {
            if (pair) {
                this->And = (this->Ay) && (pair->getAnd());
                this->Xor = (this->Ay || pair->getXor()) && !this->And;
                this->Nand = !this->And;
                this->Nor = !(this->Ay || pair->getNor());
                this->Not1 = !(this->Ay);
                this->Not2 = !(pair->getNot2());
                FLIPFLOP1(this->Ay);
                FLIPFLOP2(pair->getFlop2());
            }
            else {
                process();
            }
        }

        void kill_flop() {
            this->Flop1 = false;
            this->Flop2 = false;
        }

        //getters for desired outputs
        bool getAnd() {
            return this->And;
        }
        bool getXor() {
            return this->Xor;
        }
        bool getNand() {
            return this->Nand;
        }
        bool getNor() {
            return this->Nor;
        }
        bool getNot1() {
            return this->Not1;
        }
        bool getNot2() {
            return this->Not2;
        }
        bool getFlop1() {
            return this->Flop1;
        }
        bool getFlop2() {
            return this->Flop2;
        }

        void reset() {
            this->And = false;
            this->Xor = false;
            this->Nand = false;
            this->Nor = false;
            this->Not1 = false;
            this->Not2 = false;
            this->Flip1 = false;
            this->Flop1 = false;
            this->Flip2 = false;
            this->Flop2 = false;
            this->Ay = false;
            this->Bee = false;
        }
    };

}

