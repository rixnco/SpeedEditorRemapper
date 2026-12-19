/**************************************************************************/
/*!
    @file     BLEClientHIDReportCharacteristic.h
    @author   Eric Boucher

    @section LICENSE

    Software License Agreement (BSD License)

    Copyright (c) 2018, Eric Boucher
    All rights reserved.

    Redistribution and use in source and binary forms, with or without
    modification, are permitted provided that the following conditions are met:
    1. Redistributions of source code must retain the above copyright
    notice, this list of conditions and the following disclaimer.
    2. Redistributions in binary form must reproduce the above copyright
    notice, this list of conditions and the following disclaimer in the
    documentation and/or other materials provided with the distribution.
    3. Neither the name of the copyright holders nor the
    names of its contributors may be used to endorse or promote products
    derived from this software without specific prior written permission.

    THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS ''AS IS'' AND ANY
    EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
    WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
    DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER BE LIABLE FOR ANY
    DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
    (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
    LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND
    ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
    (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
    SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
*/
/**************************************************************************/
#ifndef BLECLIENTHIDREPORTCHARACTERISTIC_H_
#define BLECLIENTHIDREPORTCHARACTERISTIC_H_

#include "bluefruit_common.h"
#include "BLEUuid.h"
#include "BLEClientCharacteristic.h"


class BLEClientHIDReportCharacteristic : public BLEClientCharacteristic
{
  public:
    BLEClientHIDReportCharacteristic(void);

    // Destructor
    virtual ~BLEClientHIDReportCharacteristic();

    /*------------- Report Ref -------------*/
    // 0 until readReportRef() has succeeded
    uint8_t reportId() { return _report_id; }
    uint8_t reportType() { return _report_type; }

    // Reads the ID and the type of the report from the peripheral, if not
    // already known. Returns false when the read failed: it can be tried
    // again.
    bool readReportRef();
    // False: the descriptor was not found, there is nothing to read.
    bool hasReportRef() { return _report_ref_handle != BLE_GATT_HANDLE_INVALID; }


    // To be called once disconnected: another peripheral may have other
    // reports, or the same ones elsewhere.
    void forgetReportRef() { _report_ref_handle = BLE_GATT_HANDLE_INVALID; _report_id = 0; _report_type = 0; }


    /*------------- Internal usage -------------*/
    virtual bool _acceptHandle(uint16_t handle);

  protected:
    virtual void _processDescriptor(ble_gattc_desc_t* pDesc);

  public:
    uint16_t          _report_ref_handle;
    uint8_t           _report_id;
    uint8_t           _report_type;

};

#endif /* BLECLIENTHIDREPORTCHARACTERISTIC_H_ */
