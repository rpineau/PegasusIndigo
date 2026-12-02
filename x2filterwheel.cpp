#include "x2filterwheel.h"


X2FilterWheel::X2FilterWheel(const char* pszDriverSelection,
				const int& nInstanceIndex,
				SerXInterface					* pSerX, 
				TheSkyXFacadeForDriversInterface	* pTheSkyX, 
				SleeperInterface					* pSleeper,
				BasicIniUtilInterface			* pIniUtil,
				LoggerInterface					* pLogger,
				MutexInterface					* pIOMutex,
				TickCountInterface				* pTickCount)
{
	m_nPrivateMulitInstanceIndex	= nInstanceIndex;
	m_pSerX							= pSerX;		
	m_pTheSkyXForMounts				= pTheSkyX;
	m_pSleeper						= pSleeper;
	m_pIniUtil						= pIniUtil;
	m_pLogger						= pLogger;
	m_pIOMutex						= pIOMutex;
	m_pTickCount					= pTickCount;

    m_bLinked = false;
    m_bUiWaitingResync = false;
    m_PegasusIndigo.SetSerxPointer(pSerX);

}

X2FilterWheel::~X2FilterWheel()
{
	if (m_pSerX)
		delete m_pSerX;
	if (m_pIniUtil)
		delete m_pIniUtil;
	if (m_pIOMutex)
		delete m_pIOMutex;
}


int	X2FilterWheel::queryAbstraction(const char* pszName, void** ppVal)
{
	X2MutexLocker ml(GetMutex());

	*ppVal = NULL;

    if (!strcmp(pszName, SerialPortParams2Interface_Name))
        *ppVal = dynamic_cast<SerialPortParams2Interface*>(this);
    else if (!strcmp(pszName, ModalSettingsDialogInterface_Name))
        *ppVal = dynamic_cast<ModalSettingsDialogInterface*>(this);
    else if (!strcmp(pszName, X2GUIEventInterface_Name))
        *ppVal = dynamic_cast<X2GUIEventInterface*>(this);

    return SB_OK;
}


#pragma mark - Settings dialog

int X2FilterWheel::execModalSettingsDialog()
{
    int nErr = SB_OK;
    X2ModalUIUtil uiutil(this, GetTheSkyXFacadeForDrivers());
    X2GUIInterface* ui = uiutil.X2UI();
    X2GUIExchangeInterface* dx = NULL;
    bool bPressedOK = false;

    if (NULL == ui)
        return ERR_POINTER;

    if ((nErr = ui->loadUserInterface("PegasusIndigo.ui", deviceType(), m_nPrivateMulitInstanceIndex)))
        return nErr;

    if (NULL == (dx = uiutil.X2DX()))
        return ERR_POINTER;

    {
        X2MutexLocker ml(GetMutex());
        m_bUiWaitingResync = m_bLinked && m_PegasusIndigo.isResyncing();
    }
    dx->setChecked("checkBox", m_pIniUtil ? m_pIniUtil->readInt(PARENT_KEY, CHILD_KEY_RESYNC_ON_CONNECT, 1) : 1);
    dx->setEnabled("pushButton", m_bLinked && !m_bUiWaitingResync);
    if (!m_bLinked)
        dx->setText("labelStatus", "Connect the filter wheel to re-sync it.");
    else if (m_bUiWaitingResync)
        dx->setText("labelStatus", "Re-syncing: wheel is homing to filter 1...");
    else
        dx->setText("labelStatus", "");
    {
        char szPort[DRIVER_MAX_STRING];
        portNameOnToCharPtr(szPort, DRIVER_MAX_STRING);
        dx->setText("valuePort", szPort);
    }
    updateStatusLabels(dx);

    nErr = ui->exec(bPressedOK);
    m_bUiWaitingResync = false;
    if (!nErr && bPressedOK && m_pIniUtil) {
        bool bResyncOnConnect = dx->isChecked("checkBox") != 0;
        m_pIniUtil->writeInt(PARENT_KEY, CHILD_KEY_RESYNC_ON_CONNECT, bResyncOnConnect ? 1 : 0);
        X2MutexLocker ml(GetMutex());
        m_PegasusIndigo.setResyncOnConnect(bResyncOnConnect);
    }
    return nErr;
}

// Fill the status group from one WA round trip (plus the firmware version read at connect).
void X2FilterWheel::updateStatusLabels(X2GUIExchangeInterface* uiex)
{
    if (!m_bLinked) {
        uiex->setText("valueConnection", "Not connected");
        uiex->setText("valueFirmware", "N/A");
        uiex->setText("valuePosition", "N/A");
        uiex->setText("valueMotor", "N/A");
        return;
    }

    bool bStatusOk = false, bMoving = false, bResyncing = false;
    int nSlot = -1;
    int nErr;
    std::string sFirmware;
    {
        X2MutexLocker ml(GetMutex());
        nErr = m_PegasusIndigo.getDeviceStatus(bStatusOk, nSlot, bMoving);
        sFirmware = m_PegasusIndigo.cachedFirmwareVersion();
        bResyncing = m_PegasusIndigo.isResyncing();
    }

    uiex->setText("valueFirmware", sFirmware.empty() ? "Unknown" : sFirmware.c_str());
    if (nErr) {
        char szMsg[64];
        snprintf(szMsg, sizeof(szMsg), "Connected, no status reply (error %d)", nErr);
        uiex->setText("valueConnection", szMsg);
        uiex->setText("valuePosition", "Unknown");
        uiex->setText("valueMotor", "Unknown");
        return;
    }

    char szSlot[32];
    uiex->setText("valueConnection", bStatusOk ? "Connected, wheel reports OK" : "Connected, wheel reports NOT OK");
    if (nSlot >= 1)
        snprintf(szSlot, sizeof(szSlot), "Filter %d", nSlot);
    else
        snprintf(szSlot, sizeof(szSlot), "In motion");
    if (bResyncing)
        strncat(szSlot, " (re-syncing)", sizeof(szSlot) - strlen(szSlot) - 1);
    uiex->setText("valuePosition", szSlot);
    uiex->setText("valueMotor", bMoving ? "Moving" : "Idle");
}

void X2FilterWheel::uiEvent(X2GUIExchangeInterface* uiex, const char* pszEvent)
{
    if (NULL == uiex || NULL == pszEvent)
        return;

    if (!strcmp(pszEvent, "on_pushButton_clicked")) {
        if (!m_bLinked)
            return;
        int nErr;
        {
            X2MutexLocker ml(GetMutex());
            nErr = m_PegasusIndigo.startResync();
        }
        if (nErr) {
            char szMsg[128];
            snprintf(szMsg, sizeof(szMsg), "Re-sync command (WI) failed, error %d.", nErr);
            uiex->setText("labelStatus", szMsg);
            return;
        }
        m_bUiWaitingResync = true;
        uiex->setEnabled("pushButton", false);
        uiex->setText("labelStatus", "Re-syncing: wheel is homing to filter 1...");
    }
    else if (!strcmp(pszEvent, "on_timer")) {
        if (m_bLinked && m_bUiWaitingResync) {
            bool bStillResyncing;
            int nResult;
            {
                X2MutexLocker ml(GetMutex());
                m_PegasusIndigo.pollResync();
                bStillResyncing = m_PegasusIndigo.isResyncing();
                nResult = m_PegasusIndigo.lastResyncResult();
            }
            if (!bStillResyncing) {
                m_bUiWaitingResync = false;
                uiex->setEnabled("pushButton", true);
                uiex->setText("labelStatus", nResult == PLUGIN_OK
                              ? "Re-synced: wheel is at filter 1. Select a filter in TheSkyX to move."
                              : "Timed out waiting for the wheel to reach filter 1. Try power-cycling it.");
            }
        }
        updateStatusLabels(uiex);
    }
}

#pragma mark - LinkInterface

int	X2FilterWheel::establishLink(void)
{
    int nErr;
    char szPort[DRIVER_MAX_STRING];

    X2MutexLocker ml(GetMutex());
    // get serial port device name
    portNameOnToCharPtr(szPort,DRIVER_MAX_STRING);
    if (m_pIniUtil)
        m_PegasusIndigo.setResyncOnConnect(m_pIniUtil->readInt(PARENT_KEY, CHILD_KEY_RESYNC_ON_CONNECT, 1) != 0);
    nErr = m_PegasusIndigo.Connect(szPort);
    if(nErr)
        m_bLinked = false;
    else
        m_bLinked = true;

    return nErr;
}

int	X2FilterWheel::terminateLink(void)
{
    X2MutexLocker ml(GetMutex());
    m_PegasusIndigo.Disconnect();
    m_bLinked = false;
    return SB_OK;
}

bool X2FilterWheel::isLinked(void) const
{
    X2FilterWheel* pMe = (X2FilterWheel*)this;
    X2MutexLocker ml(pMe->GetMutex());
    return pMe->m_bLinked;
}

bool X2FilterWheel::isEstablishLinkAbortable(void) const	{

    return false;
}


#pragma mark - AbstractDriverInfo

void	X2FilterWheel::driverInfoDetailedInfo(BasicStringInterface& str) const
{
    str = "X2 Pegasus Astro Indigo Filter Wheel Plug In by Rodolphe Pineau";
}

double	X2FilterWheel::driverInfoVersion(void) const
{
	return PLUGIN_VERSION;
}

void X2FilterWheel::deviceInfoNameShort(BasicStringInterface& str) const
{
	str = "X2 Pegasus Astro Indigo Filter Wheel ";
}

void X2FilterWheel::deviceInfoNameLong(BasicStringInterface& str) const
{
	str = "X2 Pegasus Astro Indigo Filter Wheel ";

}

void X2FilterWheel::deviceInfoDetailedDescription(BasicStringInterface& str) const
{
    str = "X2 Pegasus Astro Indigo Filter Wheel Plug In";

}

void X2FilterWheel::deviceInfoFirmwareVersion(BasicStringInterface& str)
{
    if(m_bLinked) {
        X2MutexLocker ml(GetMutex());
        std::string sFirmware;
        m_PegasusIndigo.getFirmwareVersion(sFirmware);
        str = sFirmware.c_str();
    }
    else
        str = "N/A";
}
void X2FilterWheel::deviceInfoModel(BasicStringInterface& str)				
{
    if(m_bLinked) {
        X2MutexLocker ml(GetMutex());
        str = "Pegasus Astro Indigo Filter Wheel ";
    }
    else
        str = "N/A";
}

#pragma mark - FilterWheelMoveToInterface

int	X2FilterWheel::filterCount(int& nCount)
{
    int nErr = SB_OK;
    X2MutexLocker ml(GetMutex());
    nErr = m_PegasusIndigo.getFilterCount(nCount);
    if(nErr) {
        nErr = ERR_CMDFAILED;
    }
    return nErr;
}

int	X2FilterWheel::defaultFilterName(const int& nIndex, BasicStringInterface& strFilterNameOut)
{
	X2MutexLocker ml(GetMutex());
    switch(nIndex) {
        case 0:
            strFilterNameOut = "L";
            break;

        case 1:
            strFilterNameOut = "R";
            break;

        case 2:
            strFilterNameOut = "G";
            break;

        case 3:
            strFilterNameOut = "B";
            break;

        case 4:
            strFilterNameOut = "Ha";
            break;

        case 5:
            strFilterNameOut = "O-III";
            break;

        case 6:
            strFilterNameOut = "S-II";
            break;

        default:
            strFilterNameOut = "Unknown";
            break;

    }
    return SB_OK;
}

int	X2FilterWheel::startFilterWheelMoveTo(const int& nTargetPosition)
{
    int nErr = SB_OK;
    
    if(m_bLinked) {
        X2MutexLocker ml(GetMutex());
        nErr = m_PegasusIndigo.moveToFilterIndex(nTargetPosition+1);
        if(nErr)
            nErr = ERR_CMDFAILED;
    }
    return nErr;
}

int	X2FilterWheel::isCompleteFilterWheelMoveTo(bool& bComplete) const
{
    int nErr = SB_OK;

    if(m_bLinked) {
        X2FilterWheel* pMe = (X2FilterWheel*)this;
        X2MutexLocker ml(pMe->GetMutex());
        nErr = pMe->m_PegasusIndigo.isMoveToComplete(bComplete);
        if(nErr)
            nErr = ERR_CMDFAILED;
    }
    return nErr;
}

int	X2FilterWheel::endFilterWheelMoveTo(void)
{
	X2MutexLocker ml(GetMutex());
	return SB_OK;
}

int	X2FilterWheel::abortFilterWheelMoveTo(void)
{
	X2MutexLocker ml(GetMutex());
	return SB_OK;
}

#pragma mark -  SerialPortParams2Interface

void X2FilterWheel::portName(BasicStringInterface& str) const
{
    char szPortName[DRIVER_MAX_STRING];

    portNameOnToCharPtr(szPortName, DRIVER_MAX_STRING);

    str = szPortName;

}

void X2FilterWheel::setPortName(const char* szPort)
{
    if (m_pIniUtil)
        m_pIniUtil->writeString(PARENT_KEY, CHILD_KEY_PORTNAME, szPort);

}


void X2FilterWheel::portNameOnToCharPtr(char* pszPort, const int& nMaxSize) const
{
    if (NULL == pszPort)
        return;

    snprintf(pszPort, nMaxSize,DEF_PORT_NAME);

    if (m_pIniUtil)
        m_pIniUtil->readString(PARENT_KEY, CHILD_KEY_PORTNAME, pszPort, pszPort, nMaxSize);
    
}




