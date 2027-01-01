// SPDX-License-Identifier: GPL-2.0-or-later
#import <GameController/GameController.h>
#include "LegacyDX.h"
int k2_read_pad(unsigned index,K2Gamepad *out){
    if(!out)return 0;
    *out={};
    @autoreleasepool {
        if(index>=4)return 0;
        for(GCController *controller in GCController.controllers){
            if(controller.playerIndex!=(GCControllerPlayerIndex)index)continue;
            GCExtendedGamepad *g=[controller.extendedGamepad capture];
            if(!g)continue;
            GCControllerButtonInput *buttons[]={g.dpad.up,g.dpad.down,g.dpad.left,g.dpad.right,
                g.buttonMenu,g.buttonOptions,g.leftThumbstickButton,g.rightThumbstickButton,
                g.leftShoulder,g.rightShoulder,nil,nil,g.buttonA,g.buttonB,g.buttonX,g.buttonY};
            uint16_t bits=0;
            for(unsigned i=0;i<16;i++) if(buttons[i].isPressed)bits|=1u<<i;
            *out=k2_pad(bits,g.leftTrigger.value,g.rightTrigger.value,
              g.leftThumbstick.xAxis.value,g.leftThumbstick.yAxis.value,
              g.rightThumbstick.xAxis.value,g.rightThumbstick.yAxis.value);
            return 1;
        }
        return 0;
    }
}
